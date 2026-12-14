#include "pump_device.h"

int main(void) { return pump_device_version() == PUMP_DEVICE_VERSION ? 0 : 1; }
