#include "pump_telemetry.h"

bool telemetry_init(telemetry_store_t *store, telemetry_sample_t *storage,
                    size_t capacity) {
    if (store == NULL || storage == NULL || capacity == 0) {
        return false;
    }
    store->buf = storage;
    store->capacity = capacity;
    store->head = 0;
    store->count = 0;
    store->dropped = 0;
    return true;
}

void telemetry_push(telemetry_store_t *store, const telemetry_sample_t *sample) {
    if (store == NULL || sample == NULL || store->buf == NULL) {
        return;
    }
    if (store->count == store->capacity) {
        store->buf[store->head] = *sample;
        store->head = (store->head + 1) % store->capacity;
        store->dropped++;
    } else {
        store->buf[(store->head + store->count) % store->capacity] = *sample;
        store->count++;
    }
}

bool telemetry_pop_oldest(telemetry_store_t *store, telemetry_sample_t *out) {
    if (store == NULL || out == NULL || store->count == 0) {
        return false;
    }
    *out = store->buf[store->head];
    store->head = (store->head + 1) % store->capacity;
    store->count--;
    return true;
}

bool telemetry_peek_latest(const telemetry_store_t *store,
                           telemetry_sample_t *out) {
    if (store == NULL || out == NULL || store->count == 0) {
        return false;
    }
    *out = store->buf[(store->head + store->count - 1) % store->capacity];
    return true;
}

size_t telemetry_count(const telemetry_store_t *store) {
    return store == NULL ? 0 : store->count;
}

uint32_t telemetry_dropped(const telemetry_store_t *store) {
    return store == NULL ? 0 : store->dropped;
}
