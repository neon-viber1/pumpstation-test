#include "pump_frame.h"

#include <string.h>

#include "pump_crc16.h"

static int function_supported(uint8_t fn) {
    return fn == FRAME_FUNC_READ_REGISTERS || fn == FRAME_FUNC_WRITE_REGISTER ||
           fn == FRAME_FUNC_WRITE_MULTIPLE;
}

int frame_encode(const frame_t *f, uint8_t *out, size_t cap) {
    size_t body;
    uint16_t crc;

    if (f == NULL || out == NULL) return FRAME_ERR_NULL_ARG;
    if (f->payload_len > FRAME_MAX_PAYLOAD) return FRAME_ERR_TOO_LONG;
    if (!function_supported(f->function)) return FRAME_ERR_BAD_FUNCTION;
    body = (size_t)2 + f->payload_len;
    if (cap < body + 2) return FRAME_ERR_BUFFER_TOO_SMALL;

    out[0] = f->address;
    out[1] = f->function;
    if (f->payload_len > 0) memcpy(out + 2, f->payload, f->payload_len);
    crc = crc16_modbus(out, body);
    out[body] = (uint8_t)(crc & 0xFF);
    out[body + 1] = (uint8_t)(crc >> 8);
    return (int)(body + 2);
}

int frame_decode(const uint8_t *in, size_t len, frame_t *out) {
    size_t body;
    uint16_t want, got;

    if (in == NULL || out == NULL) return FRAME_ERR_NULL_ARG;
    if (len < FRAME_MIN_LEN) return FRAME_ERR_TOO_SHORT;
    if (len > FRAME_MAX_LEN) return FRAME_ERR_TOO_LONG;
    body = len - 2;
    want = (uint16_t)(in[body] | ((uint16_t)in[body + 1] << 8));
    got = crc16_modbus(in, body);
    if (want != got) return FRAME_ERR_BAD_CRC;
    if (!function_supported(in[1])) return FRAME_ERR_BAD_FUNCTION;

    out->address = in[0];
    out->function = in[1];
    out->payload_len = (uint8_t)(body - 2);
    memset(out->payload, 0, sizeof out->payload);
    if (body > 2) memcpy(out->payload, in + 2, body - 2);
    return FRAME_OK;
}
