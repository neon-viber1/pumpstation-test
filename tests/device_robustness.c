/*
 * Deterministic robustness test for frame_decode and the device feed path.
 * Plain C11, no heap. Usage: device_robustness [seed]
 * The seed may also be given in PUMP_ROBUSTNESS_SEED. It is printed at start
 * and on every failure.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pump_crc16.h"
#include "pump_device.h"
#include "pump_frame.h"

#define ITERATIONS 100000
#define FEED_ITERATIONS 1500
#define DEFAULT_SEED 20240617ULL
#define DEV_ADDR 0x11
#define GUARD 64
#define CANARY 0xA5

static uint64_t g_seed, g_state;
static unsigned long g_iter;
static const char *g_case = "setup";

static void fail(const char *what, long a, long b) {
    printf("device_robustness FAILED: seed=%llu iteration=%lu case=%s: %s (%ld, %ld)\n",
           (unsigned long long)g_seed, g_iter, g_case, what, a, b);
    exit(1);
}
#define CHECK(c) do { if (!(c)) fail(#c, 0, 0); } while (0)

static uint32_t rnd(void) {
    g_state = g_state * 6364136223846793005ULL + 1442695040888963407ULL;
    return (uint32_t)(g_state >> 33);
}
static uint32_t rnd_n(uint32_t n) { return rnd() % n; }

static int defined_code(int rc) {
    return rc == FRAME_OK || rc == FRAME_ERR_TOO_SHORT || rc == FRAME_ERR_TOO_LONG ||
           rc == FRAME_ERR_BAD_CRC || rc == FRAME_ERR_BAD_FUNCTION;
}
static int valid_func(uint8_t f) {
    return f == FRAME_FUNC_READ_REGISTERS || f == FRAME_FUNC_WRITE_REGISTER ||
           f == FRAME_FUNC_WRITE_MULTIPLE;
}

/* Guarded copy: data ends exactly at a canary region; guard bytes must survive. */
static uint8_t g_arena[GUARD + 128 + GUARD];

static int decode_guarded(const uint8_t *in, size_t len, frame_t *out) {
    uint8_t *p = g_arena + GUARD + 128 - len;
    int rc;
    memset(g_arena, CANARY, sizeof g_arena);
    if (len) memcpy(p, in, len);
    rc = frame_decode(len ? p : g_arena + GUARD, len, out);
    for (size_t i = 0; i < GUARD; i++)
        if (g_arena[i] != CANARY || g_arena[GUARD + 128 + i] != CANARY)
            fail("guard bytes modified", (long)i, (long)len);
    if (len && memcmp(p, in, len) != 0) fail("input modified", 0, (long)len);
    return rc;
}

static void check_decode(const uint8_t *in, size_t len, int expect_valid_len) {
    frame_t f;
    int rc;
    memset(&f, 0x5A, sizeof f);
    rc = decode_guarded(in, len, &f);
    if (!defined_code(rc)) fail("undefined return code", rc, (long)len);
    if (len < FRAME_MIN_LEN && rc != FRAME_ERR_TOO_SHORT) fail("short not classified", rc, (long)len);
    if (len > FRAME_MAX_LEN && rc != FRAME_ERR_TOO_LONG) fail("long not classified", rc, (long)len);
    if (expect_valid_len && (len < FRAME_MIN_LEN || len > FRAME_MAX_LEN)) fail("bad length", 0, (long)len);
    if (rc == FRAME_OK) {
        if (f.payload_len > FRAME_MAX_PAYLOAD) fail("payload_len too big", f.payload_len, 0);
        if ((size_t)f.payload_len + FRAME_MIN_LEN != len) fail("payload_len mismatch", f.payload_len, (long)len);
        if (!valid_func(f.function)) fail("accepted bad function", f.function, 0);
    } else {
        uint8_t *b = (uint8_t *)&f;
        for (size_t i = 0; i < sizeof f; i++)
            if (b[i] != 0x5A) fail("out modified on error", rc, (long)i);
    }
}

static void fill_random(uint8_t *b, size_t n) {
    for (size_t i = 0; i < n; i++) b[i] = (uint8_t)rnd();
}

static size_t make_valid(uint8_t *out, int sample) {
    frame_t f;
    int n;
    static const uint8_t funcs[3] = {0x03, 0x06, 0x10};
    memset(&f, 0, sizeof f);
    f.address = sample ? DEV_ADDR : (uint8_t)rnd();
    f.function = sample ? PUMP_DEVICE_FUNC_SAMPLE : funcs[rnd_n(3)];
    f.payload_len = sample ? PUMP_DEVICE_SAMPLE_PAYLOAD_LEN : (uint8_t)rnd_n(FRAME_MAX_PAYLOAD + 1);
    fill_random(f.payload, f.payload_len);
    n = frame_encode(&f, out, FRAME_MAX_LEN);
    if (n < FRAME_MIN_LEN) fail("frame_encode failed", n, 0);
    return (size_t)n;
}

static void fix_crc(uint8_t *b, size_t len) {
    uint16_t c = crc16_modbus(b, len - 2);
    b[len - 2] = (uint8_t)(c & 0xFF);
    b[len - 1] = (uint8_t)(c >> 8);
}

/* Applies a random mutation; returns the new length (<= 80). */
static size_t mutate(uint8_t *b, size_t len, int *crc_fixed) {
    *crc_fixed = 0;
    switch (rnd_n(6)) {
    case 0: for (uint32_t k = 1 + rnd_n(3); k; k--) b[rnd_n((uint32_t)len)] ^= (uint8_t)(1u << rnd_n(8)); break;
    case 1: b[rnd_n((uint32_t)len)] = (uint8_t)rnd(); break;
    case 2: len = rnd_n((uint32_t)len); break;
    case 3: { size_t extra = 1 + rnd_n(44); if (len + extra > 80) extra = 80 - len; fill_random(b + len, extra); len += extra; break; }
    case 4: b[1] = (uint8_t)rnd(); break;
    default: b[1] = (uint8_t)rnd(); fix_crc(b, len); *crc_fixed = 1; break;
    }
    return len;
}

static void phase_decode(void) {
    uint8_t buf[80], orig[FRAME_MAX_LEN];
    frame_t f;
    for (g_iter = 0; g_iter < ITERATIONS; g_iter++) {
        if (g_iter % 2 == 0) {
            size_t len = rnd_n(81);
            g_case = "random";
            fill_random(buf, len);
            check_decode(buf, len, 0);
        } else {
            size_t len = make_valid(buf, 0), olen = len;
            int fixed, rc;
            g_case = "mutated";
            memcpy(orig, buf, len);
            if (decode_guarded(buf, len, &f) != FRAME_OK) fail("valid frame rejected", 0, (long)len);
            if ((size_t)f.payload_len + FRAME_MIN_LEN != len || memcmp(f.payload, buf + 2, f.payload_len) != 0)
                fail("round trip mismatch", 0, 0);
            if (rnd_n(4) == 0) { /* single bit flip must always be detected */
                size_t pos = rnd_n((uint32_t)len);
                g_case = "bitflip";
                buf[pos] ^= (uint8_t)(1u << rnd_n(8));
                rc = decode_guarded(buf, len, &f);
                if (rc == FRAME_OK) fail("single bit flip accepted", (long)pos, 0);
                if (rc != FRAME_ERR_BAD_CRC) fail("bit flip not BAD_CRC", rc, (long)pos);
                continue;
            }
            len = mutate(buf, len, &fixed);
            check_decode(buf, len, 0);
            if (fixed && len == olen && !valid_func(buf[1])) {
                if (decode_guarded(buf, len, &f) != FRAME_ERR_BAD_FUNCTION)
                    fail("recomputed CRC bad function not classified", buf[1], 0);
            }
        }
    }
}

/* ---- device feed ---- */
static pump_device_sample_t g_store[8];

static void dev_setup(pump_device_t *d) {
    pump_device_config_t cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.address = DEV_ADDR;
    cfg.storage = g_store;
    cfg.capacity = 8;
    cfg.high_pressure_kpa.threshold = 800;
    cfg.high_pressure_kpa.hysteresis = 20;
    cfg.high_pressure_kpa.persist = 2;
    cfg.low_level_mm.threshold = 100;
    cfg.low_level_mm.hysteresis = 10;
    cfg.low_level_mm.persist = 1;
    if (pump_device_init(d, &cfg) != PUMP_DEVICE_OK) fail("device init", 0, 0);
}

static void feed(pump_device_t *d, const uint8_t *p, size_t len, size_t *total_in) {
    size_t pos = 0;
    while (pos < len) {
        size_t chunk = 1 + rnd_n(64), before = d->rx_len;
        int rc;
        if (chunk > len - pos) chunk = len - pos;
        rc = pump_device_feed_bytes(d, p + pos, chunk);
        if (rc < 0) fail("feed returned error", rc, 0);
        /* Each accepted sample frame is 18 bytes long. */
        if ((size_t)rc * 18 > chunk + before) fail("too many frames accepted", rc, (long)chunk);
        if (d->rx_len > PUMP_DEVICE_RX_WINDOW) fail("rx window overflow", d->rx_len, 0);
        pos += chunk;
        *total_in += chunk;
    }
}

static void drain(pump_device_t *d) {
    pump_device_sample_t s;
    int n = 0, rc;
    while ((rc = pump_device_next_sample(d, &s)) == 1)
        if (++n > 8) fail("more samples than capacity", n, 0);
    if (rc != 0) fail("next_sample bad code", rc, 0);
}

static void check_report(pump_device_t *d) {
    uint8_t out[PUMP_DEVICE_REPORT_FRAME_LEN + 8];
    int rc;
    (void)pump_device_alarm_state(d);
    rc = pump_device_encode_report(d, out, sizeof out);
    if (rc != PUMP_DEVICE_REPORT_FRAME_LEN && rc != PUMP_DEVICE_ERR_EMPTY) fail("report code", rc, 0);
    rc = pump_device_encode_report(d, out, PUMP_DEVICE_REPORT_FRAME_LEN - 1);
    if (rc != PUMP_DEVICE_ERR_EMPTY && rc != PUMP_DEVICE_ERR_BUFFER_TOO_SMALL) fail("small cap code", rc, 0);
}

static void phase_feed(void) {
    pump_device_t dev;
    uint8_t buf[256], valid[FRAME_MAX_LEN];
    size_t total = 0;
    int n_ok_phase = 0;
    dev_setup(&dev);
    for (g_iter = 0; g_iter < FEED_ITERATIONS; g_iter++) {
        size_t len;
        int fixed;
        if (g_iter % 2 == 0) {
            g_case = "feed-random";
            len = rnd_n(120);
            fill_random(buf, len);
        } else {
            g_case = "feed-mutated";
            len = make_valid(buf, 1);
            if (rnd_n(2)) len = mutate(buf, len, &fixed);
            /* append a second valid frame so frames are split across calls */
            if (rnd_n(2) && len + FRAME_MAX_LEN < sizeof buf) len += make_valid(buf + len, 1);
        }
        feed(&dev, buf, len, &total);
        check_report(&dev);
        if (g_iter % 16 == 0) drain(&dev);
        if (g_iter % 50 == 0) {
            /* resynchronisation: a clean valid sample frame is accepted after garbage */
            size_t vl = make_valid(valid, 1);
            int rc = 0;
            g_case = "resync";
            drain(&dev);
            for (size_t i = 0; i < vl; i++) {
                int r = pump_device_feed_bytes(&dev, valid + i, 1);
                if (r < 0) fail("feed error", r, 0);
                rc += r;
            }
            if (rc < 1) fail("valid frame not accepted after garbage", rc, 0);
            n_ok_phase++;
        }
    }
    CHECK(n_ok_phase > 0);
}

/* ---- corpus ---- */
static int hexval(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static int code_from_name(const char *s) {
    if (!strcmp(s, "FRAME_ERR_TOO_SHORT")) return FRAME_ERR_TOO_SHORT;
    if (!strcmp(s, "FRAME_ERR_TOO_LONG")) return FRAME_ERR_TOO_LONG;
    if (!strcmp(s, "FRAME_ERR_BAD_CRC")) return FRAME_ERR_BAD_CRC;
    if (!strcmp(s, "FRAME_ERR_BAD_FUNCTION")) return FRAME_ERR_BAD_FUNCTION;
    if (!strcmp(s, "FRAME_OK")) return FRAME_OK;
    fail("unknown code name in corpus", 0, 0);
    return 0;
}

static void phase_corpus(void) {
    const char *path = PUMP_TEST_DATA_DIR "/known_bad_frames.txt";
    FILE *fp = fopen(path, "r");
    char line[512], name[64], hex[256], code[64];
    int count = 0;
    g_case = "corpus";
    if (!fp) { printf("cannot open %s\n", path); fail("corpus missing", 0, 0); }
    while (fgets(line, sizeof line, fp)) {
        uint8_t b[128];
        size_t n = 0;
        pump_device_t dev;
        frame_t f;
        if (line[0] == '#' || line[0] == '\n') continue;
        if (sscanf(line, "%63s %255s %63s", name, hex, code) != 3) fail("bad corpus line", count, 0);
        if (strcmp(hex, "-") != 0) {
            size_t hl = strlen(hex);
            if (hl % 2 || hl / 2 > sizeof b) fail("bad corpus hex", count, 0);
            for (size_t i = 0; i < hl; i += 2) {
                int h = hexval(hex[i]), l = hexval(hex[i + 1]);
                if (h < 0 || l < 0) fail("bad hex digit", count, 0);
                b[n++] = (uint8_t)(h * 16 + l);
            }
        }
        g_iter = (unsigned long)count;
        if (decode_guarded(b, n, &f) != code_from_name(code)) {
            printf("corpus entry %s\n", name);
            fail("corpus frame wrong code", decode_guarded(b, n, &f), code_from_name(code));
        }
        dev_setup(&dev);
        if (n && pump_device_feed_bytes(&dev, b, n) != 0) fail("corpus frame accepted by device", count, 0);
        if (pump_device_next_sample(&dev, &(pump_device_sample_t){0}) != 0) fail("corpus produced a sample", count, 0);
        count++;
    }
    fclose(fp);
    if (count < 5) fail("corpus too small", count, 0);
}

int main(int argc, char **argv) {
    const char *env = getenv("PUMP_ROBUSTNESS_SEED");
    g_seed = DEFAULT_SEED;
    if (argc > 1) g_seed = strtoull(argv[1], NULL, 10);
    else if (env && *env) g_seed = strtoull(env, NULL, 10);
    g_state = g_seed;
    printf("device_robustness seed=%llu\n", (unsigned long long)g_seed);
    phase_corpus();
    phase_decode();
    phase_feed();
    printf("device_robustness OK seed=%llu\n", (unsigned long long)g_seed);
    return 0;
}
