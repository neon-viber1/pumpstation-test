// Includes only the public gateway headers: no C device declarations may leak.
#include "byte_transport.hpp"
#include "frame_collector.hpp"

#ifdef PUMP_DEVICE_H
#error "pump_device.h leaked through a public gateway header"
#endif
#ifdef PUMP_TELEMETRY_H
#error "pump_telemetry.h leaked through a public gateway header"
#endif

int main() { return 0; }
