#include "pump_alarm.h"

#include <stddef.h>
#include <string.h>

static void eval_one(alarm_state_t *st, unsigned idx, uint32_t bit,
                     const alarm_limit_t *lim, uint16_t value, int high,
                     alarm_result_t *res) {
    int violating;
    int clear;

    if (high) {
        violating = value >= lim->threshold;
        clear = lim->hysteresis < lim->threshold
                    ? value < (uint16_t)(lim->threshold - lim->hysteresis)
                    : value == 0;
    } else {
        uint32_t level = (uint32_t)lim->threshold + lim->hysteresis;
        violating = value <= lim->threshold;
        clear = level < UINT16_MAX ? value > level : value == UINT16_MAX;
    }

    if (st->active & bit) {
        if (clear) {
            st->active &= ~bit;
            st->counter[idx] = 0;
            res->cleared |= bit;
        }
    } else if (violating) {
        uint8_t need = lim->persist ? lim->persist : 1;
        if (st->counter[idx] < UINT8_MAX) {
            st->counter[idx]++;
        }
        if (st->counter[idx] >= need) {
            st->active |= bit;
            st->counter[idx] = 0;
            res->raised |= bit;
        }
    } else {
        st->counter[idx] = 0;
    }
}

void alarm_reset(alarm_state_t *state) {
    if (!state) {
        return;
    }
    memset(state, 0, sizeof *state);
}

alarm_result_t alarm_evaluate(alarm_state_t *state, const alarm_config_t *cfg,
                              const telemetry_sample_t *s) {
    alarm_result_t res = {0, 0, 0};
    if (!state || !cfg || !s) {
        return res;
    }
    eval_one(state, 0, ALARM_HIGH_PRESSURE, &cfg->high_pressure_kpa, s->pressure_kpa, 1, &res);
    eval_one(state, 1, ALARM_LOW_PRESSURE, &cfg->low_pressure_kpa, s->pressure_kpa, 0, &res);
    eval_one(state, 2, ALARM_HIGH_CURRENT, &cfg->high_current_ma, s->motor_current_ma, 1, &res);
    eval_one(state, 3, ALARM_LOW_LEVEL, &cfg->low_level_mm, s->level_mm, 0, &res);
    eval_one(state, 4, ALARM_HIGH_LEVEL, &cfg->high_level_mm, s->level_mm, 1, &res);
    res.active = state->active;
    return res;
}
