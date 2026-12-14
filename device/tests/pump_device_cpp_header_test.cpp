#include "pump_device.h"

static_assert(PUMP_DEVICE_VERSION ==
              PUMP_DEVICE_VERSION_MAJOR * 10000 + PUMP_DEVICE_VERSION_MINOR * 100 +
                  PUMP_DEVICE_VERSION_PATCH);

int main() {
    pump_device_sample_t storage[2] = {};
    pump_device_config_t cfg = {};
    pump_device_t dev;
    unsigned char out[PUMP_DEVICE_REPORT_FRAME_LEN];

    cfg.address = 7;
    cfg.storage = storage;
    cfg.capacity = 2;
    if (pump_device_init(&dev, &cfg) != 0) return 1;
    if (pump_device_feed_bytes(&dev, nullptr, 0) != 0) return 1;
    if (pump_device_encode_report(&dev, out, sizeof out) != PUMP_DEVICE_ERR_EMPTY)
        return 1;
    return pump_device_version() == PUMP_DEVICE_VERSION ? 0 : 1;
}
