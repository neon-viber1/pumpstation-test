#include <stdio.h>
#include <string.h>
#include "pump_crc16.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void) {
    const uint8_t empty[1] = {0};
    const uint8_t req[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x0A};
    const uint8_t two[] = {0x02, 0x07};
    const char *check = "123456789";
    uint8_t frame[8];
    uint16_t crc;

    CHECK(crc16_modbus(empty, 0) == 0xFFFF);
    CHECK(crc16_modbus(NULL, 0) == 0xFFFF);

    crc = crc16_modbus(req, sizeof req);
    CHECK(crc == 0xCDC5);
    CHECK((crc & 0xFF) == 0xC5 && (crc >> 8) == 0xCD);

    CHECK(crc16_modbus((const uint8_t *)check, strlen(check)) == 0x4B37);
    CHECK(crc16_modbus(two, sizeof two) == 0x1241);

    memcpy(frame, req, sizeof req);
    frame[6] = (uint8_t)(crc & 0xFF);
    frame[7] = (uint8_t)(crc >> 8);
    CHECK(crc16_modbus(frame, sizeof frame) == 0x0000);

    return failures ? 1 : 0;
}
