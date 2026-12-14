#include "pump_alarm.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

/* Config with every alarm effectively disabled except those a test enables. */
static alarm_config_t base_cfg(void) {
    alarm_config_t c;
    alarm_limit_t hi = {UINT16_MAX, 0, 1};
    alarm_limit_t lo = {0, 0, 1};
    c.high_pressure_kpa = hi;
    c.low_pressure_kpa = lo;
    c.high_current_ma = hi;
    c.low_level_mm = lo;
    c.high_level_mm = hi;
    /* disabled limits above can still trip at the extremes; tests avoid them */
    return c;
}

static alarm_result_t feed(alarm_state_t *st, const alarm_config_t *c, uint16_t p,
                           uint16_t cur, uint16_t lvl) {
    telemetry_sample_t s = {0, 0, p, lvl, cur, 0};
    return alarm_evaluate(st, c, &s);
}

static alarm_result_t pr(alarm_state_t *st, const alarm_config_t *c, uint16_t p) {
    return feed(st, c, p, 100, 500);
}

static void test_persistence(void) {
    alarm_config_t c = base_cfg();
    alarm_state_t st;
    alarm_result_t r;
    c.high_pressure_kpa = (alarm_limit_t){500, 20, 3};
    alarm_reset(&st);
    r = pr(&st, &c, 510); CHECK(r.active == 0 && r.raised == 0);
    r = pr(&st, &c, 510); CHECK(r.active == 0 && r.raised == 0);
    r = pr(&st, &c, 510); CHECK(r.raised == ALARM_HIGH_PRESSURE && r.active == ALARM_HIGH_PRESSURE);
    r = pr(&st, &c, 510); CHECK(r.raised == 0 && r.active == ALARM_HIGH_PRESSURE);

    /* interrupted run restarts */
    alarm_reset(&st);
    pr(&st, &c, 510); pr(&st, &c, 510); pr(&st, &c, 400);
    r = pr(&st, &c, 510); CHECK(r.active == 0);
    r = pr(&st, &c, 510); CHECK(r.active == 0);
    r = pr(&st, &c, 510); CHECK(r.raised == ALARM_HIGH_PRESSURE);
}

static void test_hold_and_clear(void) {
    alarm_config_t c = base_cfg();
    alarm_state_t st;
    alarm_result_t r;
    c.high_pressure_kpa = (alarm_limit_t){500, 20, 1};
    alarm_reset(&st);
    r = pr(&st, &c, 500); CHECK(r.raised == ALARM_HIGH_PRESSURE); /* inclusive */
    r = pr(&st, &c, 490); CHECK(r.active && !r.cleared);
    r = pr(&st, &c, 481); CHECK(r.active && !r.cleared);
    r = pr(&st, &c, 480); CHECK(r.active && !r.cleared);
    r = pr(&st, &c, 479); CHECK(r.active == 0 && r.cleared == ALARM_HIGH_PRESSURE);
    r = pr(&st, &c, 470); CHECK(r.cleared == 0 && r.raised == 0);
}

static void test_chatter(void) {
    alarm_config_t c = base_cfg();
    alarm_state_t st;
    static const uint16_t seq[] = {505, 495, 505, 495, 502, 490};
    unsigned i, raised = 0, cleared = 0;
    c.high_pressure_kpa = (alarm_limit_t){500, 20, 1};
    alarm_reset(&st);
    for (i = 0; i < sizeof seq / sizeof seq[0]; i++) {
        alarm_result_t r = pr(&st, &c, seq[i]);
        raised += r.raised != 0;
        cleared += r.cleared != 0;
    }
    CHECK(raised == 1 && cleared == 0);
    /* low side */
    c = base_cfg();
    c.low_pressure_kpa = (alarm_limit_t){100, 20, 1};
    alarm_reset(&st);
    raised = cleared = 0;
    {
        static const uint16_t lseq[] = {95, 105, 95, 115, 119, 95};
        for (i = 0; i < sizeof lseq / sizeof lseq[0]; i++) {
            alarm_result_t r = pr(&st, &c, lseq[i]);
            raised += r.raised != 0;
            cleared += r.cleared != 0;
        }
    }
    CHECK(raised == 1 && cleared == 0);
}

static void test_all_types(void) {
    alarm_config_t c = base_cfg();
    alarm_state_t st;
    alarm_result_t r;
    c.high_pressure_kpa = (alarm_limit_t){500, 20, 1};
    c.low_pressure_kpa = (alarm_limit_t){100, 20, 1};
    c.high_current_ma = (alarm_limit_t){3000, 200, 1};
    c.low_level_mm = (alarm_limit_t){200, 50, 1};
    c.high_level_mm = (alarm_limit_t){1800, 50, 1};

    alarm_reset(&st);
    r = feed(&st, &c, 90, 100, 1000); CHECK(r.raised == ALARM_LOW_PRESSURE);
    r = feed(&st, &c, 120, 100, 1000); CHECK(r.active == ALARM_LOW_PRESSURE && !r.cleared);
    r = feed(&st, &c, 121, 100, 1000); CHECK(r.active == 0 && r.cleared == ALARM_LOW_PRESSURE);

    r = feed(&st, &c, 300, 3100, 1000); CHECK(r.raised == ALARM_HIGH_CURRENT);
    r = feed(&st, &c, 300, 2800, 1000); CHECK(r.active == ALARM_HIGH_CURRENT);
    r = feed(&st, &c, 300, 2799, 1000); CHECK(r.cleared == ALARM_HIGH_CURRENT && r.active == 0);

    r = feed(&st, &c, 300, 100, 150); CHECK(r.raised == ALARM_LOW_LEVEL);
    r = feed(&st, &c, 300, 100, 250); CHECK(r.active == ALARM_LOW_LEVEL);
    r = feed(&st, &c, 300, 100, 251); CHECK(r.cleared == ALARM_LOW_LEVEL);

    r = feed(&st, &c, 300, 100, 1850); CHECK(r.raised == ALARM_HIGH_LEVEL);
    r = feed(&st, &c, 300, 100, 1750); CHECK(r.active == ALARM_HIGH_LEVEL);
    r = feed(&st, &c, 300, 100, 1749); CHECK(r.cleared == ALARM_HIGH_LEVEL);

    /* several at once */
    alarm_reset(&st);
    r = feed(&st, &c, 600, 4000, 1000);
    CHECK(r.raised == (ALARM_HIGH_PRESSURE | ALARM_HIGH_CURRENT));
    CHECK(r.active == r.raised);
    r = feed(&st, &c, 300, 4000, 1000);
    CHECK(r.cleared == ALARM_HIGH_PRESSURE && r.active == ALARM_HIGH_CURRENT && r.raised == 0);
}

static void test_persist_zero(void) {
    alarm_config_t c = base_cfg();
    alarm_state_t st;
    alarm_result_t r;
    c.high_pressure_kpa = (alarm_limit_t){500, 20, 0};
    alarm_reset(&st);
    r = pr(&st, &c, 600); CHECK(r.raised == ALARM_HIGH_PRESSURE);
}

static void test_reset(void) {
    alarm_config_t c = base_cfg();
    alarm_state_t st, fresh;
    alarm_result_t r;
    c.high_pressure_kpa = (alarm_limit_t){500, 20, 3};
    alarm_reset(&fresh);
    alarm_reset(&st);
    pr(&st, &c, 600); pr(&st, &c, 600);
    alarm_reset(&st);
    CHECK(memcmp(&st, &fresh, sizeof st) == 0);
    r = pr(&st, &c, 600); CHECK(r.active == 0);
    pr(&st, &c, 600); r = pr(&st, &c, 600); CHECK(r.raised == ALARM_HIGH_PRESSURE);
    alarm_reset(&st);
    CHECK(st.active == 0 && memcmp(&st, &fresh, sizeof st) == 0);
}

static void test_extremes(void) {
    alarm_config_t c = base_cfg();
    alarm_state_t st;
    alarm_result_t r;
    /* hysteresis larger than threshold: clear level saturates at 0 */
    c.high_pressure_kpa = (alarm_limit_t){10, 50, 1};
    alarm_reset(&st);
    r = pr(&st, &c, 20); CHECK(r.raised == ALARM_HIGH_PRESSURE);
    r = pr(&st, &c, 1); CHECK(r.active && !r.cleared);
    r = pr(&st, &c, 0); CHECK(r.cleared == ALARM_HIGH_PRESSURE);
    /* low threshold near UINT16_MAX: threshold + hysteresis would overflow */
    c = base_cfg();
    c.low_pressure_kpa = (alarm_limit_t){65000, 1000, 1};
    alarm_reset(&st);
    r = pr(&st, &c, 100); CHECK(r.raised == ALARM_LOW_PRESSURE);
    r = pr(&st, &c, 65534); CHECK(r.active == ALARM_LOW_PRESSURE);
    r = pr(&st, &c, 65535); CHECK(r.cleared == ALARM_LOW_PRESSURE);
    /* counter saturation with large persist */
    c = base_cfg();
    c.high_pressure_kpa = (alarm_limit_t){500, 0, 255};
    alarm_reset(&st);
    {
        int i;
        for (i = 0; i < 254; i++) { r = pr(&st, &c, 600); CHECK(r.active == 0); }
        r = pr(&st, &c, 600); CHECK(r.raised == ALARM_HIGH_PRESSURE);
    }
    /* NULL arguments */
    r = alarm_evaluate(NULL, &c, &(telemetry_sample_t){0});
    CHECK(r.active == 0 && r.raised == 0 && r.cleared == 0);
    alarm_reset(NULL);
}

int main(void) {
    test_persistence();
    test_hold_and_clear();
    test_chatter();
    test_all_types();
    test_persist_zero();
    test_reset();
    test_extremes();
    if (failures) { printf("%d failure(s)\n", failures); return 1; }
    printf("alarm_test ok\n");
    return 0;
}
