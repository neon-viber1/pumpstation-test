#ifndef PUMP_TELEMETRY_H
#define PUMP_TELEMETRY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t timestamp_s;
    uint16_t flow_lpm;
    uint16_t pressure_kpa;
    uint16_t level_mm;
    uint16_t motor_current_ma;
    uint16_t flags;
} telemetry_sample_t;

/* Fixed-capacity ring buffer. Storage is provided by the caller. */
typedef struct {
    telemetry_sample_t *buf;
    size_t capacity;
    size_t head; /* index of the oldest sample */
    size_t count;
    uint32_t dropped; /* samples overwritten because the store was full */
} telemetry_store_t;

/* Returns false if store or storage is NULL or capacity is 0. */
bool telemetry_init(telemetry_store_t *store, telemetry_sample_t *storage,
                    size_t capacity);

/* Appends a sample. When full, overwrites the oldest and counts it as dropped. */
void telemetry_push(telemetry_store_t *store, const telemetry_sample_t *sample);

/* Removes the oldest sample into out. Returns false (out untouched) if empty. */
bool telemetry_pop_oldest(telemetry_store_t *store, telemetry_sample_t *out);

/* Copies the newest sample into out without removing it. False if empty. */
bool telemetry_peek_latest(const telemetry_store_t *store,
                           telemetry_sample_t *out);

size_t telemetry_count(const telemetry_store_t *store);
uint32_t telemetry_dropped(const telemetry_store_t *store);

#ifdef __cplusplus
}
#endif

#endif
