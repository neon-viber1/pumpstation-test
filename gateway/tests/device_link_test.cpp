#include "pump_device.h"

int main() {
    pump_device_sample_t storage[2] = {};
    pump_device_config_t cfg = {};
    pump_device_t dev;
    unsigned char out[PUMP_DEVICE_REPORT_FRAME_LEN];

    cfg.address = 1;
    cfg.storage = storage;
    cfg.capacity = 2;
    if (pump_device_init(&dev, &cfg) != 0) return 1;
    if (pump_device_encode_report(&dev, out, sizeof out) != PUMP_DEVICE_ERR_EMPTY)
        return 1;
    return pump_device_alarm_state(&dev) == 0 ? 0 : 1;
}
