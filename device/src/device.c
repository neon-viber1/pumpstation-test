#include "pump_device.h"

#include <string.h>

#include "pump_alarm.h"
#include "pump_frame.h"
#include "pump_telemetry.h"

int pump_device_version(void) { return PUMP_DEVICE_VERSION; }

static void store_load(const pump_device_t *dev, telemetry_store_t *s) {
    s->buf = dev->cfg.storage;
    s->capacity = dev->cfg.capacity;
    s->head = dev->head;
    s->count = dev->count;
    s->dropped = dev->dropped;
}

static void store_save(pump_device_t *dev, const telemetry_store_t *s) {
    dev->head = s->head;
    dev->count = s->count;
    dev->dropped = s->dropped;
}

static alarm_limit_t limit_of(const pump_device_limit_t *l) {
    alarm_limit_t r;
    r.threshold = l->threshold;
    r.hysteresis = l->hysteresis;
    r.persist = l->persist;
    return r;
}

static void alarm_cfg_load(const pump_device_t *dev, alarm_config_t *c) {
    c->high_pressure_kpa = limit_of(&dev->cfg.high_pressure_kpa);
    c->low_pressure_kpa = limit_of(&dev->cfg.low_pressure_kpa);
    c->high_current_ma = limit_of(&dev->cfg.high_current_ma);
    c->low_level_mm = limit_of(&dev->cfg.low_level_mm);
    c->high_level_mm = limit_of(&dev->cfg.high_level_mm);
}

static void put16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xFFu);
}

static uint16_t get16(const uint8_t *p) {
    return (uint16_t)(((unsigned)p[0] << 8) | p[1]);
}

static void put_sample(uint8_t *p, const pump_device_sample_t *s) {
    p[0] = (uint8_t)(s->timestamp_s >> 24);
    p[1] = (uint8_t)(s->timestamp_s >> 16);
    p[2] = (uint8_t)(s->timestamp_s >> 8);
    p[3] = (uint8_t)s->timestamp_s;
    put16(p + 4, s->flow_lpm);
    put16(p + 6, s->pressure_kpa);
    put16(p + 8, s->level_mm);
    put16(p + 10, s->motor_current_ma);
    put16(p + 12, s->flags);
}

static void get_sample(const uint8_t *p, pump_device_sample_t *s) {
    s->timestamp_s = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
                     ((uint32_t)p[2] << 8) | (uint32_t)p[3];
    s->flow_lpm = get16(p + 4);
    s->pressure_kpa = get16(p + 6);
    s->level_mm = get16(p + 8);
    s->motor_current_ma = get16(p + 10);
    s->flags = get16(p + 12);
}

int pump_device_init(pump_device_t *dev, const pump_device_config_t *cfg) {
    telemetry_store_t store;
    alarm_state_t alarm;

    if (dev == NULL || cfg == NULL) return PUMP_DEVICE_ERR_NULL_ARG;
    if (!telemetry_init(&store, cfg->storage, cfg->capacity))
        return PUMP_DEVICE_ERR_BAD_CONFIG;
    memset(dev, 0, sizeof *dev);
    dev->cfg = *cfg;
    store_save(dev, &store);
    alarm_reset(&alarm);
    dev->alarm_active = alarm.active;
    memcpy(dev->alarm_counter, alarm.counter, sizeof dev->alarm_counter);
    return PUMP_DEVICE_OK;
}

static void accept_sample(pump_device_t *dev, const pump_device_sample_t *s) {
    telemetry_store_t store;
    alarm_state_t alarm;
    alarm_config_t acfg;

    store_load(dev, &store);
    telemetry_push(&store, s);
    store_save(dev, &store);

    alarm.active = dev->alarm_active;
    memcpy(alarm.counter, dev->alarm_counter, sizeof alarm.counter);
    alarm_cfg_load(dev, &acfg);
    (void)alarm_evaluate(&alarm, &acfg, s);
    dev->alarm_active = alarm.active;
    memcpy(dev->alarm_counter, alarm.counter, sizeof dev->alarm_counter);
}

/* Tries every start offset of the window; returns 1 if a sample was accepted,
 * 0 otherwise. A decoded frame consumes the whole window. */
static int try_decode(pump_device_t *dev) {
    size_t off;
    frame_t f;

    for (off = 0; dev->rx_len - off >= FRAME_MIN_LEN; off++) {
        if (frame_decode(dev->rx + off, dev->rx_len - off, &f) != FRAME_OK)
            continue;
        if (f.address == dev->cfg.address &&
            f.function == PUMP_DEVICE_FUNC_SAMPLE &&
            f.payload_len != PUMP_DEVICE_SAMPLE_PAYLOAD_LEN) {
            /* A sample frame has a fixed length, so this is a CRC collision
             * on a prefix of a longer frame; keep sliding. */
            continue;
        }
        dev->rx_len = 0;
        if (f.address == dev->cfg.address &&
            f.function == PUMP_DEVICE_FUNC_SAMPLE) {
            pump_device_sample_t s;
            get_sample(f.payload, &s);
            accept_sample(dev, &s);
            return 1;
        }
        return 0;
    }
    return 0;
}

int pump_device_feed_bytes(pump_device_t *dev, const uint8_t *data,
                           size_t len) {
    size_t i;
    int accepted = 0;

    if (dev == NULL || (data == NULL && len != 0)) return PUMP_DEVICE_ERR_NULL_ARG;
    for (i = 0; i < len; i++) {
        if (dev->rx_len == PUMP_DEVICE_RX_WINDOW) {
            memmove(dev->rx, dev->rx + 1, PUMP_DEVICE_RX_WINDOW - 1);
            dev->rx_len--;
        }
        dev->rx[dev->rx_len++] = data[i];
        accepted += try_decode(dev);
    }
    return accepted;
}

int pump_device_next_sample(pump_device_t *dev, pump_device_sample_t *out) {
    telemetry_store_t store;
    bool ok;

    if (dev == NULL || out == NULL) return PUMP_DEVICE_ERR_NULL_ARG;
    store_load(dev, &store);
    ok = telemetry_pop_oldest(&store, out);
    store_save(dev, &store);
    return ok ? 1 : 0;
}

uint32_t pump_device_alarm_state(const pump_device_t *dev) {
    return dev == NULL ? 0u : dev->alarm_active;
}

int pump_device_encode_report(const pump_device_t *dev, uint8_t *out,
                              size_t cap) {
    telemetry_store_t store;
    pump_device_sample_t s;
    frame_t f;
    int n;

    if (dev == NULL || out == NULL) return PUMP_DEVICE_ERR_NULL_ARG;
    store_load(dev, &store);
    if (!telemetry_peek_latest(&store, &s)) return PUMP_DEVICE_ERR_EMPTY;
    if (cap < PUMP_DEVICE_REPORT_FRAME_LEN)
        return PUMP_DEVICE_ERR_BUFFER_TOO_SMALL;

    f.address = dev->cfg.address;
    f.function = PUMP_DEVICE_FUNC_REPORT;
    f.payload_len = PUMP_DEVICE_REPORT_PAYLOAD_LEN;
    memset(f.payload, 0, sizeof f.payload);
    f.payload[0] = PUMP_DEVICE_SAMPLE_PAYLOAD_LEN + 2;
    put_sample(f.payload + 1, &s);
    put16(f.payload + 15, (uint16_t)dev->alarm_active);
    n = frame_encode(&f, out, cap);
    return n < 0 ? PUMP_DEVICE_ERR_BUFFER_TOO_SMALL : n;
}
