#include <stdio.h>
#include <string.h>
#include "pump_frame.h"
#include "pump_crc16.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static frame_t make(uint8_t addr, uint8_t fn, const uint8_t *p, uint8_t n) {
    frame_t f;
    memset(&f, 0, sizeof f);
    f.address = addr; f.function = fn; f.payload_len = n;
    if (n) memcpy(f.payload, p, n);
    return f;
}

static void roundtrip(uint8_t addr, uint8_t fn, const uint8_t *p, uint8_t n) {
    uint8_t buf[FRAME_MAX_LEN];
    frame_t in = make(addr, fn, p, n), out;
    int len = frame_encode(&in, buf, sizeof buf);
    CHECK(len == n + 4);
    CHECK(frame_decode(buf, (size_t)len, &out) == FRAME_OK);
    CHECK(out.address == addr && out.function == fn && out.payload_len == n);
    CHECK(n == 0 || memcmp(out.payload, p, n) == 0);
}

static void put_crc(uint8_t *b, size_t body) {
    uint16_t c = crc16_modbus(b, body);
    b[body] = (uint8_t)(c & 0xFF);
    b[body + 1] = (uint8_t)(c >> 8);
}

int main(void) {
    const uint8_t rd[] = {0x00, 0x00, 0x00, 0x0A};
    const uint8_t wr[] = {0x00, 0x01, 0x00, 0x03};
    const uint8_t wm[] = {0x00, 0x01, 0x00, 0x02, 0x04, 0x00, 0x0A, 0x01, 0x02};
    uint8_t big[FRAME_MAX_PAYLOAD], buf[64], guard[16], valid[FRAME_MAX_LEN];
    const uint8_t vec[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x0A, 0xC5, 0xCD};
    frame_t f, out;
    size_t i, len;
    int b, r;

    for (i = 0; i < sizeof big; i++) big[i] = (uint8_t)(i * 7 + 1);

    roundtrip(0x01, FRAME_FUNC_READ_REGISTERS, rd, sizeof rd);
    roundtrip(0x11, FRAME_FUNC_WRITE_REGISTER, wr, sizeof wr);
    roundtrip(0xF7, FRAME_FUNC_WRITE_MULTIPLE, wm, sizeof wm);
    roundtrip(0x01, FRAME_FUNC_READ_REGISTERS, NULL, 0);
    roundtrip(0x02, FRAME_FUNC_WRITE_MULTIPLE, big, 32);

    /* known vector */
    f = make(0x01, 0x03, rd, 4);
    CHECK(frame_encode(&f, buf, sizeof buf) == 8);
    CHECK(memcmp(buf, vec, 8) == 0);

    /* maximum length */
    f = make(1, 0x10, big, 32);
    CHECK(frame_encode(&f, buf, sizeof buf) == 36);
    f.payload_len = 33;
    CHECK(frame_encode(&f, buf, sizeof buf) == FRAME_ERR_TOO_LONG);
    memset(buf, 0, sizeof buf);
    CHECK(frame_decode(buf, 37, &out) == FRAME_ERR_TOO_LONG);

    /* truncation */
    f = make(0x01, 0x10, wm, sizeof wm);
    r = frame_encode(&f, valid, sizeof valid);
    CHECK(r == 13);
    for (len = 0; len < (size_t)r; len++)
        CHECK(frame_decode(valid, len, &out) ==
              (len < FRAME_MIN_LEN ? FRAME_ERR_TOO_SHORT : FRAME_ERR_BAD_CRC));

    /* bit flips */
    for (i = 0; i < (size_t)r; i++)
        for (b = 0; b < 8; b++) {
            uint8_t c[FRAME_MAX_LEN];
            memcpy(c, valid, (size_t)r);
            c[i] ^= (uint8_t)(1u << b);
            CHECK(frame_decode(c, (size_t)r, &out) == FRAME_ERR_BAD_CRC);
        }

    /* bad function with valid CRC */
    {
        uint8_t bad[] = {0x01, 0x07, 0x00, 0x01, 0, 0};
        put_crc(bad, 4);
        CHECK(frame_decode(bad, sizeof bad, &out) == FRAME_ERR_BAD_FUNCTION);
        f = make(1, 0x07, wr, 4);
        CHECK(frame_encode(&f, buf, sizeof buf) == FRAME_ERR_BAD_FUNCTION);
    }

    /* decode leaves out untouched on error */
    memset(&out, 0xAB, sizeof out);
    CHECK(frame_decode(valid, 2, &out) == FRAME_ERR_TOO_SHORT);
    CHECK(out.address == 0xAB && out.payload_len == 0xAB);

    /* small buffer, no overrun */
    f = make(1, 0x06, wr, 4);
    memset(guard, 0x5A, sizeof guard);
    CHECK(frame_encode(&f, guard, 7) == FRAME_ERR_BUFFER_TOO_SMALL);
    for (i = 0; i < sizeof guard; i++) CHECK(guard[i] == 0x5A);
    CHECK(frame_encode(&f, guard, 8) == 8);

    /* null args */
    CHECK(frame_encode(NULL, buf, sizeof buf) == FRAME_ERR_NULL_ARG);
    CHECK(frame_encode(&f, NULL, 8) == FRAME_ERR_NULL_ARG);
    CHECK(frame_decode(NULL, 8, &out) == FRAME_ERR_NULL_ARG);
    CHECK(frame_decode(valid, 8, NULL) == FRAME_ERR_NULL_ARG);

    /* distinct codes */
    {
        int c[] = {FRAME_OK, FRAME_ERR_TOO_SHORT, FRAME_ERR_TOO_LONG, FRAME_ERR_BAD_CRC,
                   FRAME_ERR_BAD_FUNCTION, FRAME_ERR_NULL_ARG, FRAME_ERR_BUFFER_TOO_SMALL};
        size_t j;
        for (i = 0; i < 7; i++)
            for (j = i + 1; j < 7; j++) CHECK(c[i] != c[j]);
    }

    if (failures) { printf("%d failure(s)\n", failures); return 1; }
    printf("frame tests passed\n");
    return 0;
}
