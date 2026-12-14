#ifndef PUMP_FRAME_H
#define PUMP_FRAME_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Modbus-RTU-style frame:
 *   address(1) function(1) payload(0..32) crc16(2, low byte first)
 * The CRC-16/MODBUS covers address, function and payload.
 */
#define FRAME_MAX_PAYLOAD 32
#define FRAME_MIN_LEN 4
#define FRAME_MAX_LEN (FRAME_MAX_PAYLOAD + FRAME_MIN_LEN)

#define FRAME_FUNC_READ_REGISTERS 0x03
#define FRAME_FUNC_WRITE_REGISTER 0x06
#define FRAME_FUNC_WRITE_MULTIPLE 0x10

typedef struct {
    uint8_t address;
    uint8_t function;
    uint8_t payload_len;
    uint8_t payload[FRAME_MAX_PAYLOAD];
} frame_t;

typedef enum {
    FRAME_OK = 0,
    FRAME_ERR_TOO_SHORT = -1,
    FRAME_ERR_TOO_LONG = -2,
    FRAME_ERR_BAD_CRC = -3,
    FRAME_ERR_BAD_FUNCTION = -4,
    FRAME_ERR_NULL_ARG = -5,
    FRAME_ERR_BUFFER_TOO_SMALL = -6
} frame_status_t;

/*
 * Encodes f into out (capacity cap). Returns the number of bytes written
 * (always > 0) or a negative frame_status_t. Nothing is written on error.
 * Errors: NULL_ARG, TOO_LONG (payload_len > 32), BAD_FUNCTION,
 * BUFFER_TOO_SMALL.
 */
int frame_encode(const frame_t *f, uint8_t *out, size_t cap);

/*
 * Decodes len bytes at in. Returns FRAME_OK (0) or a negative frame_status_t;
 * *out is modified only on success. Checks run in this order: length
 * (TOO_SHORT < 4, TOO_LONG > 36), CRC (BAD_CRC), function (BAD_FUNCTION).
 */
int frame_decode(const uint8_t *in, size_t len, frame_t *out);

#ifdef __cplusplus
}
#endif

#endif
