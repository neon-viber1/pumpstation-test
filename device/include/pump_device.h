#ifndef PUMP_DEVICE_H
#define PUMP_DEVICE_H

#include <stddef.h>
#include <stdint.h>

#include "pump_telemetry.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Public C ABI of the device side. Plain structs, fixed-width types, no heap:
 * the caller owns the pump_device_t object and the sample storage.
 */
#define PUMP_DEVICE_VERSION_MAJOR 1
#define PUMP_DEVICE_VERSION_MINOR 0
#define PUMP_DEVICE_VERSION_PATCH 0
#define PUMP_DEVICE_VERSION \
    (PUMP_DEVICE_VERSION_MAJOR * 10000 + PUMP_DEVICE_VERSION_MINOR * 100 + \
     PUMP_DEVICE_VERSION_PATCH)

#define PUMP_DEVICE_OK 0
#define PUMP_DEVICE_ERR_NULL_ARG (-1)
#define PUMP_DEVICE_ERR_BAD_CONFIG (-2)
#define PUMP_DEVICE_ERR_EMPTY (-3)
#define PUMP_DEVICE_ERR_BUFFER_TOO_SMALL (-4)

/* Frame layout (see docs/README.md). */
#define PUMP_DEVICE_FUNC_SAMPLE 0x10
#define PUMP_DEVICE_FUNC_REPORT 0x03
#define PUMP_DEVICE_SAMPLE_PAYLOAD_LEN 14
#define PUMP_DEVICE_REPORT_PAYLOAD_LEN 17
#define PUMP_DEVICE_REPORT_FRAME_LEN 21
#define PUMP_DEVICE_RX_WINDOW 36

/* Alarm bits returned by pump_device_alarm_state. */
#define PUMP_DEVICE_ALARM_HIGH_PRESSURE 0x01u
#define PUMP_DEVICE_ALARM_LOW_PRESSURE 0x02u
#define PUMP_DEVICE_ALARM_HIGH_CURRENT 0x04u
#define PUMP_DEVICE_ALARM_LOW_LEVEL 0x08u
#define PUMP_DEVICE_ALARM_HIGH_LEVEL 0x10u

/* Same plain struct as telemetry_sample_t: timestamp_s, flow_lpm,
 * pressure_kpa, level_mm, motor_current_ma, flags. */
typedef telemetry_sample_t pump_device_sample_t;

typedef struct {
    uint16_t threshold;
    uint16_t hysteresis;
    uint8_t persist;
} pump_device_limit_t;

typedef struct {
    uint8_t address;
    pump_device_sample_t *storage; /* caller-provided, capacity entries */
    size_t capacity;
    pump_device_limit_t high_pressure_kpa;
    pump_device_limit_t low_pressure_kpa;
    pump_device_limit_t high_current_ma;
    pump_device_limit_t low_level_mm;
    pump_device_limit_t high_level_mm;
} pump_device_config_t;

/* Caller-allocated device state. Treat the fields as private. */
typedef struct {
    pump_device_config_t cfg;
    uint8_t rx[PUMP_DEVICE_RX_WINDOW];
    uint8_t rx_len;
    size_t head;
    size_t count;
    uint32_t dropped;
    uint32_t alarm_active;
    uint8_t alarm_counter[5];
} pump_device_t;

/* Returns PUMP_DEVICE_VERSION. */
int pump_device_version(void);

/* Returns 0, or a negative PUMP_DEVICE_ERR_* (NULL arg, NULL storage, zero
 * capacity). */
int pump_device_init(pump_device_t *dev, const pump_device_config_t *cfg);

/*
 * Streams bytes in and decodes frames. Returns the number of sample frames
 * accepted by this call (valid CRC, own address, function 0x10, 14-byte
 * payload) or a negative error. Garbage and bad frames only resynchronise.
 */
int pump_device_feed_bytes(pump_device_t *dev, const uint8_t *data, size_t len);

/* Pops the oldest sample: 1 if popped, 0 if empty, negative on NULL. */
int pump_device_next_sample(pump_device_t *dev, pump_device_sample_t *out);

/* Current alarm bitmask (PUMP_DEVICE_ALARM_*); 0 if dev is NULL. */
uint32_t pump_device_alarm_state(const pump_device_t *dev);

/*
 * Encodes a function 0x03 reply carrying the latest sample and alarm mask.
 * Returns the frame length (21) or a negative error (NULL, EMPTY,
 * BUFFER_TOO_SMALL).
 */
int pump_device_encode_report(const pump_device_t *dev, uint8_t *out,
                              size_t cap);

#ifdef __cplusplus
}
#endif

#endif
