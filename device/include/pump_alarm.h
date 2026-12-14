#ifndef PUMP_ALARM_H
#define PUMP_ALARM_H

#include <stdint.h>

#include "pump_telemetry.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Alarm evaluation over telemetry samples. No heap; all state lives in the
 * caller-provided alarm_state_t.
 *
 * High alarms (pressure, current, level): a sample violates when
 * value >= threshold. An active alarm clears when value < threshold -
 * hysteresis. If hysteresis >= threshold the clear level saturates at 0 and
 * the alarm clears only when value == 0.
 *
 * Low alarms (pressure, level): a sample violates when value <= threshold.
 * An active alarm clears when value > threshold + hysteresis. If that sum
 * would exceed UINT16_MAX the alarm clears only when value == UINT16_MAX.
 *
 * Values inside the hysteresis band neither trip nor clear an alarm; an
 * inactive alarm needs `persist` consecutive violating samples to trip, and
 * any non-violating sample restarts that count. persist 0 behaves as 1.
 */

enum {
    ALARM_HIGH_PRESSURE = 1u << 0,
    ALARM_LOW_PRESSURE = 1u << 1,
    ALARM_HIGH_CURRENT = 1u << 2,
    ALARM_LOW_LEVEL = 1u << 3,
    ALARM_HIGH_LEVEL = 1u << 4
};

#define ALARM_COUNT 5

typedef struct {
    uint16_t threshold;
    uint16_t hysteresis;
    uint8_t persist; /* consecutive violating samples needed to trip */
} alarm_limit_t;

typedef struct {
    alarm_limit_t high_pressure_kpa;
    alarm_limit_t low_pressure_kpa;
    alarm_limit_t high_current_ma;
    alarm_limit_t low_level_mm;
    alarm_limit_t high_level_mm;
} alarm_config_t;

typedef struct {
    uint32_t active;
    uint8_t counter[ALARM_COUNT];
} alarm_state_t;

typedef struct {
    uint32_t active;  /* alarms active after this sample */
    uint32_t raised;  /* alarms that tripped on this sample */
    uint32_t cleared; /* alarms that cleared on this sample */
} alarm_result_t;

/* Returns the state to a fresh one (nothing active, counters zero). */
void alarm_reset(alarm_state_t *state);

/* Evaluates one sample. NULL arguments yield an all-zero result. */
alarm_result_t alarm_evaluate(alarm_state_t *state, const alarm_config_t *cfg,
                              const telemetry_sample_t *sample);

#ifdef __cplusplus
}
#endif

#endif
