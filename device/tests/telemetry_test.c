#include "pump_telemetry.h"

#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static telemetry_sample_t mk(uint32_t t) {
    telemetry_sample_t s = { t, (uint16_t)(t + 1), (uint16_t)(t + 2),
                             (uint16_t)(t + 3), (uint16_t)(t + 4), (uint16_t)(t + 5) };
    return s;
}

static bool popt(telemetry_store_t *st, uint32_t t) {
    telemetry_sample_t o;
    telemetry_sample_t e = mk(t);
    return telemetry_pop_oldest(st, &o) && o.timestamp_s == t && o.flow_lpm == e.flow_lpm &&
           o.pressure_kpa == e.pressure_kpa && o.level_mm == e.level_mm &&
           o.motor_current_ma == e.motor_current_ma && o.flags == e.flags;
}

static void push_t(telemetry_store_t *st, uint32_t t) {
    telemetry_sample_t s = mk(t);
    telemetry_push(st, &s);
}

static void test_init(void) {
    telemetry_store_t st;
    telemetry_sample_t buf[2];
    CHECK(!telemetry_init(NULL, buf, 2));
    CHECK(!telemetry_init(&st, NULL, 2));
    CHECK(!telemetry_init(&st, buf, 0));
    CHECK(telemetry_init(&st, buf, 2));
}

static void test_empty(void) {
    telemetry_store_t st;
    telemetry_sample_t buf[4], out = mk(99);
    CHECK(telemetry_init(&st, buf, 4));
    CHECK(!telemetry_pop_oldest(&st, &out));
    CHECK(!telemetry_peek_latest(&st, &out));
    CHECK(out.timestamp_s == 99 && out.flags == mk(99).flags);
    CHECK(telemetry_count(&st) == 0);
    CHECK(telemetry_dropped(&st) == 0);
}

static void test_fifo_peek(void) {
    telemetry_store_t st;
    telemetry_sample_t buf[4], out;
    CHECK(telemetry_init(&st, buf, 4));
    push_t(&st, 1); push_t(&st, 2); push_t(&st, 3);
    CHECK(telemetry_count(&st) == 3);
    CHECK(telemetry_peek_latest(&st, &out) && out.timestamp_s == 3);
    CHECK(telemetry_count(&st) == 3);
    CHECK(popt(&st, 1)); CHECK(popt(&st, 2)); CHECK(popt(&st, 3));
    CHECK(!telemetry_pop_oldest(&st, &out));
    CHECK(telemetry_dropped(&st) == 0);
}

static void test_overflow(void) {
    telemetry_store_t st;
    telemetry_sample_t buf[3], out;
    CHECK(telemetry_init(&st, buf, 3));
    push_t(&st, 1); push_t(&st, 2); push_t(&st, 3);
    CHECK(telemetry_count(&st) == 3 && telemetry_dropped(&st) == 0);
    push_t(&st, 4);
    CHECK(telemetry_count(&st) == 3 && telemetry_dropped(&st) == 1);
    push_t(&st, 5);
    CHECK(telemetry_count(&st) == 3 && telemetry_dropped(&st) == 2);
    CHECK(telemetry_peek_latest(&st, &out) && out.timestamp_s == 5);
    CHECK(popt(&st, 3)); CHECK(popt(&st, 4)); CHECK(popt(&st, 5));
    CHECK(telemetry_dropped(&st) == 2); /* pops do not change dropped */
    push_t(&st, 6); /* usable after drain */
    CHECK(popt(&st, 6));
}

static void test_wraparound(void) {
    telemetry_store_t st;
    telemetry_sample_t buf[3];
    uint32_t next_pop = 1, t;
    CHECK(telemetry_init(&st, buf, 3));
    push_t(&st, 1); push_t(&st, 2);
    for (t = 3; t < 20; t++) {
        push_t(&st, t);
        CHECK(popt(&st, next_pop));
        next_pop++;
        CHECK(telemetry_count(&st) == 2);
    }
    CHECK(telemetry_dropped(&st) == 0);
    CHECK(st.head < st.capacity);
}

static void test_capacity_one(void) {
    telemetry_store_t st;
    telemetry_sample_t buf[1], out;
    CHECK(telemetry_init(&st, buf, 1));
    push_t(&st, 1);
    push_t(&st, 2);
    push_t(&st, 3);
    CHECK(telemetry_count(&st) == 1 && telemetry_dropped(&st) == 2);
    CHECK(telemetry_peek_latest(&st, &out) && out.timestamp_s == 3);
    CHECK(popt(&st, 3));
    CHECK(!telemetry_peek_latest(&st, &out));
}

int main(void) {
    test_init();
    test_empty();
    test_fifo_peek();
    test_overflow();
    test_wraparound();
    test_capacity_one();
    if (failures == 0) {
        printf("telemetry tests: all passed\n");
    }
    return failures != 0;
}
