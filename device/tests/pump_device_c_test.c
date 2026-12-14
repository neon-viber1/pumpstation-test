#include "pump_device.h"

#include <stdio.h>
#include <string.h>

#include "pump_frame.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

#define ADDR 5

static pump_device_sample_t storage[4];

static void setup(pump_device_t *dev) {
    pump_device_config_t cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.address = ADDR;
    cfg.storage = storage;
    cfg.capacity = 4;
    cfg.high_pressure_kpa.threshold = 500;
    cfg.high_pressure_kpa.hysteresis = 20;
    cfg.high_pressure_kpa.persist = 2;
    cfg.low_pressure_kpa.threshold = 0;
    cfg.low_pressure_kpa.persist = 1;
    cfg.high_current_ma.threshold = 65535;
    cfg.high_current_ma.persist = 1;
    cfg.low_level_mm.threshold = 0;
    cfg.low_level_mm.persist = 1;
    cfg.high_level_mm.threshold = 65535;
    cfg.high_level_mm.persist = 1;
    CHECK(pump_device_init(dev, &cfg) == 0);
}

static size_t make_frame(uint8_t addr, uint8_t fn, uint32_t ts, uint16_t pressure,
                         uint8_t *out) {
    frame_t f;
    uint8_t *p = f.payload;
    f.address = addr;
    f.function = fn;
    f.payload_len = 14;
    memset(p, 0, 14);
    p[0] = (uint8_t)(ts >> 24); p[1] = (uint8_t)(ts >> 16);
    p[2] = (uint8_t)(ts >> 8);  p[3] = (uint8_t)ts;
    p[6] = (uint8_t)(pressure >> 8); p[7] = (uint8_t)pressure;
    p[8] = 0x01; p[9] = 0x00; /* level 256 */
    return (size_t)frame_encode(&f, out, FRAME_MAX_LEN);
}

static void test_version(void) {
    CHECK(PUMP_DEVICE_VERSION == 10000);
    CHECK(pump_device_version() == PUMP_DEVICE_VERSION);
}

static void test_init(void) {
    pump_device_t dev;
    pump_device_config_t cfg;
    memset(&cfg, 0, sizeof cfg);
    CHECK(pump_device_init(NULL, &cfg) == PUMP_DEVICE_ERR_NULL_ARG);
    CHECK(pump_device_init(&dev, NULL) == PUMP_DEVICE_ERR_NULL_ARG);
    CHECK(pump_device_init(&dev, &cfg) == PUMP_DEVICE_ERR_BAD_CONFIG);
    cfg.storage = storage;
    CHECK(pump_device_init(&dev, &cfg) == PUMP_DEVICE_ERR_BAD_CONFIG);
}

static void test_feed_whole_and_bytewise(void) {
    pump_device_t dev;
    pump_device_sample_t s;
    uint8_t buf[FRAME_MAX_LEN];
    size_t n = make_frame(ADDR, 0x10, 1000, 300, buf), i;

    setup(&dev);
    CHECK(pump_device_feed_bytes(&dev, buf, n) == 1);
    CHECK(pump_device_next_sample(&dev, &s) == 1);
    CHECK(s.timestamp_s == 1000 && s.pressure_kpa == 300 && s.level_mm == 256);
    CHECK(pump_device_next_sample(&dev, &s) == 0);

    n = make_frame(ADDR, 0x10, 2000, 310, buf);
    for (i = 0; i < n; i++)
        CHECK(pump_device_feed_bytes(&dev, buf + i, 1) == (i == n - 1 ? 1 : 0));
    CHECK(pump_device_next_sample(&dev, &s) == 1 && s.timestamp_s == 2000);
}

static void test_resync(void) {
    pump_device_t dev;
    pump_device_sample_t s;
    uint8_t buf[64], good[FRAME_MAX_LEN], bad[FRAME_MAX_LEN];
    size_t n = make_frame(ADDR, 0x10, 7, 100, good), m, k = 0;

    setup(&dev);
    m = make_frame(ADDR, 0x10, 8, 100, bad);
    bad[m - 1] ^= 0xFF; /* corrupt CRC */
    memset(buf, 0xA5, 5); k = 5;
    memcpy(buf + k, bad, m); k += m;
    memcpy(buf + k, good, n); k += n;
    CHECK(pump_device_feed_bytes(&dev, buf, k) == 1);
    CHECK(pump_device_next_sample(&dev, &s) == 1 && s.timestamp_s == 7);
    CHECK(pump_device_next_sample(&dev, &s) == 0);
}

static void test_ignored_frames(void) {
    pump_device_t dev;
    pump_device_sample_t s;
    uint8_t buf[FRAME_MAX_LEN];
    frame_t f;
    size_t n = make_frame(ADDR + 1, 0x10, 1, 100, buf);

    setup(&dev);
    CHECK(pump_device_feed_bytes(&dev, buf, n) == 0);
    n = make_frame(ADDR, 0x06, 1, 100, buf);
    CHECK(pump_device_feed_bytes(&dev, buf, n) == 0);
    f.address = ADDR; f.function = 0x10; f.payload_len = 3;
    memset(f.payload, 1, 3);
    n = (size_t)frame_encode(&f, buf, sizeof buf);
    CHECK(pump_device_feed_bytes(&dev, buf, n) == 0);
    CHECK(pump_device_next_sample(&dev, &s) == 0);
    CHECK(pump_device_feed_bytes(&dev, NULL, 0) == 0);
    CHECK(pump_device_feed_bytes(&dev, NULL, 1) == PUMP_DEVICE_ERR_NULL_ARG);
    CHECK(pump_device_feed_bytes(NULL, buf, 1) == PUMP_DEVICE_ERR_NULL_ARG);
}

static void test_overwrite(void) {
    pump_device_t dev;
    pump_device_sample_t s;
    uint8_t buf[FRAME_MAX_LEN];
    uint32_t t;
    size_t n;

    setup(&dev);
    for (t = 1; t <= 6; t++) {
        n = make_frame(ADDR, 0x10, t, 100, buf);
        CHECK(pump_device_feed_bytes(&dev, buf, n) == 1);
    }
    for (t = 3; t <= 6; t++)
        CHECK(pump_device_next_sample(&dev, &s) == 1 && s.timestamp_s == t);
    CHECK(pump_device_next_sample(&dev, &s) == 0);
    CHECK(pump_device_next_sample(NULL, &s) == PUMP_DEVICE_ERR_NULL_ARG);
    CHECK(pump_device_next_sample(&dev, NULL) == PUMP_DEVICE_ERR_NULL_ARG);
}

static void test_alarm_and_report(void) {
    pump_device_t dev;
    uint8_t buf[FRAME_MAX_LEN], rep[PUMP_DEVICE_REPORT_FRAME_LEN];
    frame_t f;
    size_t n;

    setup(&dev);
    CHECK(pump_device_alarm_state(&dev) == 0);
    CHECK(pump_device_alarm_state(NULL) == 0);
    CHECK(pump_device_encode_report(&dev, rep, sizeof rep) == PUMP_DEVICE_ERR_EMPTY);

    n = make_frame(ADDR, 0x10, 10, 510, buf);
    pump_device_feed_bytes(&dev, buf, n);
    CHECK(pump_device_alarm_state(&dev) == 0); /* persist 2 */
    n = make_frame(ADDR, 0x10, 11, 520, buf);
    pump_device_feed_bytes(&dev, buf, n);
    CHECK(pump_device_alarm_state(&dev) == PUMP_DEVICE_ALARM_HIGH_PRESSURE);

    CHECK(pump_device_encode_report(&dev, rep, sizeof rep) == 21);
    CHECK(frame_decode(rep, sizeof rep, &f) == FRAME_OK);
    CHECK(f.address == ADDR && f.function == 0x03 && f.payload_len == 17);
    CHECK(f.payload[0] == 16);
    CHECK(f.payload[1] == 0 && f.payload[4] == 11); /* timestamp 11 */
    CHECK(f.payload[7] == 0x02 && f.payload[8] == 0x08); /* 520 */
    CHECK(f.payload[15] == 0 && f.payload[16] == 1); /* alarm mask */

    CHECK(pump_device_encode_report(&dev, rep, 20) == PUMP_DEVICE_ERR_BUFFER_TOO_SMALL);
    CHECK(pump_device_encode_report(NULL, rep, sizeof rep) == PUMP_DEVICE_ERR_NULL_ARG);
    CHECK(pump_device_encode_report(&dev, NULL, sizeof rep) == PUMP_DEVICE_ERR_NULL_ARG);
}

int main(void) {
    test_version();
    test_init();
    test_feed_whole_and_bytewise();
    test_resync();
    test_ignored_frames();
    test_overwrite();
    test_alarm_and_report();
    if (failures) { printf("%d failure(s)\n", failures); return 1; }
    printf("pump_device_c_test: ok\n");
    return 0;
}
