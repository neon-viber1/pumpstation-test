#ifndef PUMP_CRC16_H
#define PUMP_CRC16_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * CRC-16/MODBUS: reflected polynomial 0xA001, initial value 0xFFFF.
 * The result is a host-order value; on the wire send the low byte first.
 * len == 0 returns 0xFFFF. data may be NULL only when len is 0.
 */
uint16_t crc16_modbus(const uint8_t *data, size_t len);

#ifdef __cplusplus
}
#endif

#endif
