#include <cstdint>
#include "pump_crc16.h"

int main() {
    const std::uint8_t req[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x0A};
    return crc16_modbus(req, sizeof req) == 0xCDC5 ? 0 : 1;
}
