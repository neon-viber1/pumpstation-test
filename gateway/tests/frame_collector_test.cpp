#include <cstdint>
#include <cstdio>
#include <memory>
#include <random>
#include <vector>

#include "frame_collector.hpp"
#include "pump_frame.h"  // test-side encoder only

using namespace pump;
using Bytes = std::vector<std::byte>;

static int failures;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static constexpr std::uint8_t kAddr = 5;

static Bytes frame(std::uint8_t addr, std::uint8_t fn, const Sample& s) {
    frame_t f{};
    f.address = addr;
    f.function = fn;
    f.payload_len = 14;
    auto p = f.payload;
    const auto byte_of = [](std::uint32_t v, unsigned shift) {
        return static_cast<std::uint8_t>((v >> shift) & 0xFFu);
    };
    p[0] = byte_of(s.timestamp_s, 24); p[1] = byte_of(s.timestamp_s, 16);
    p[2] = byte_of(s.timestamp_s, 8);  p[3] = byte_of(s.timestamp_s, 0);
    auto put = [&](int i, std::uint16_t v) { p[i] = byte_of(v, 8); p[i + 1] = byte_of(v, 0); };
    put(4, s.flow_lpm); put(6, s.pressure_kpa); put(8, s.level_mm);
    put(10, s.motor_current_ma); put(12, s.flags);
    std::uint8_t out[FRAME_MAX_LEN];
    int n = frame_encode(&f, out, sizeof out);
    Bytes r;
    for (int i = 0; i < n; ++i) r.push_back(std::byte{out[i]});
    return r;
}

static Sample mk(std::uint32_t ts, std::uint16_t pressure = 300) {
    return Sample{ts, static_cast<std::uint16_t>(ts + 1), pressure,
                  static_cast<std::uint16_t>(ts + 3), static_cast<std::uint16_t>(ts + 4),
                  static_cast<std::uint16_t>(ts + 5)};
}

static Bytes frame(const Sample& s) { return frame(kAddr, 0x10, s); }

static void append(Bytes& a, const Bytes& b) { a.insert(a.end(), b.begin(), b.end()); }

static Bytes noise(std::initializer_list<int> v) {
    Bytes r;
    for (int x : v) r.push_back(std::byte(x));
    return r;
}

struct Rig {
    FakeTransport* t;
    FrameCollector c;
    explicit Rig(CollectorConfig cfg = {})
        : t(nullptr), c(make(cfg, t), cfg) {}
    static std::unique_ptr<ByteTransport> make(CollectorConfig&, FakeTransport*& out) {
        auto p = std::make_unique<FakeTransport>();
        out = p.get();
        return p;
    }
    void pushChunks(const Bytes& b, std::size_t chunk) {
        for (std::size_t i = 0; i < b.size(); i += chunk)
            t->push({b.data() + i, std::min(chunk, b.size() - i)});
    }
    std::vector<Sample> drain() {
        std::vector<Sample> v;
        while (auto s = c.nextSample()) v.push_back(*s);
        return v;
    }
};

static CollectorConfig cfg() {
    CollectorConfig c;
    c.address = kAddr;
    return c;
}

int main() {
    const Sample a = mk(1000), b = mk(2000);
    const Bytes fa = frame(a), fb = frame(b);

    { // (a) whole frame, (j), (k)
        Rig r(cfg());
        CHECK(r.c.poll() == 0);
        CHECK(!r.c.nextSample() && !r.c.nextAlarmEdge());
        r.t->push(fa);
        CHECK(r.c.poll() == 1);
        CHECK(r.c.pendingSamples().size() == 1);
        auto s = r.c.nextSample();
        CHECK(s && *s == a);
        CHECK(!r.c.nextSample());
        CHECK(r.c.pendingSamples().empty());
    }
    { // (b) byte per read
        Rig r(cfg());
        r.pushChunks(fa, 1);
        CHECK(r.c.poll() == 1);
        CHECK(r.drain() == std::vector<Sample>{a});
    }
    // (c) split at every offset
    for (std::size_t k = 1; k < fa.size(); ++k) {
        Rig r(cfg());
        r.t->push({fa.data(), k});
        CHECK(r.c.poll() == 0);
        r.t->push({fa.data() + k, fa.size() - k});
        CHECK(r.c.poll() == 1);
        CHECK(r.drain() == std::vector<Sample>{a});
    }
    { // (d) back to back
        Rig r(cfg());
        Bytes s = fa; append(s, fb);
        r.t->push(s);
        CHECK(r.c.poll() == 2);
        CHECK((r.drain() == std::vector<Sample>{a, b}));
    }
    { // (e) garbage before, between, after
        Rig r(cfg());
        Bytes s = noise({0x00, 0xFF, 0x55, 0x10, 0x03});
        append(s, fa); append(s, noise({0x00, 0xFF, 0x55, 0x10, 0x03}));
        append(s, fb); append(s, noise({0xAA, 0x05, 0x10}));
        r.pushChunks(s, 3);
        CHECK(r.c.poll() == 2);
        CHECK((r.drain() == std::vector<Sample>{a, b}));
    }
    { // (f) partial frame prefix before a real frame
        Rig r(cfg());
        Bytes s(fb.begin(), fb.begin() + 9);
        append(s, fa);
        r.t->push(s);
        CHECK(r.c.poll() == 1);
        CHECK(r.drain() == std::vector<Sample>{a});
    }
    { // (g) CRC error
        Rig r(cfg());
        Bytes bad = fa;
        bad[6] ^= std::byte{0x01};
        Bytes s = bad; append(s, fb);
        r.t->push(s);
        CHECK(r.c.poll() == 1);
        CHECK(r.drain() == std::vector<Sample>{b});
    }
    { // (h) other address / function
        Rig r(cfg());
        Bytes s = frame(kAddr + 1, 0x10, a);
        append(s, frame(kAddr, 0x06, a));
        r.t->push(s);
        CHECK(r.c.poll() == 0);
        CHECK(!r.c.nextSample());
        r.t->push(fb);
        CHECK(r.c.poll() == 1);
    }
    { // (i) alarm edges
        auto c = cfg();
        c.high_pressure_kpa = {500, 20, 2};
        Rig r(c);
        Bytes s;
        append(s, frame(mk(1, 600)));
        append(s, frame(mk(2, 600)));  // raised here (persist 2)
        append(s, frame(mk(3, 490)));  // in band, stays
        append(s, frame(mk(4, 400)));  // cleared
        r.pushChunks(s, 7);
        CHECK(r.c.poll() == 4);
        auto e1 = r.c.nextAlarmEdge();
        auto e2 = r.c.nextAlarmEdge();
        CHECK(e1 && *e1 == (AlarmEdge{Alarm::HighPressure, AlarmEdgeKind::Raised, 2}));
        CHECK(e2 && *e2 == (AlarmEdge{Alarm::HighPressure, AlarmEdgeKind::Cleared, 4}));
        CHECK(!r.c.nextAlarmEdge());
        CHECK(!r.c.alarmState().any());
        // raise again and check state
        Rig r2(c);
        r2.t->push(frame(mk(1, 600))); r2.t->push(frame(mk(2, 600)));
        r2.c.poll();
        CHECK(r2.c.alarmState().test(Alarm::HighPressure));
        CHECK(!r2.c.alarmState().test(Alarm::LowLevel));
    }
    { // (l) random chunking of 50 frames with noise, plus many frames in one read
        std::mt19937 rng(12345);
        Bytes stream;
        std::vector<Sample> expect;
        for (std::uint32_t i = 0; i < 50; ++i) {
            int n = rng() % 4;
            for (int j = 0; j < n; ++j) stream.push_back(std::byte(0x80 | (rng() % 0x70)));
            expect.push_back(mk(10 + i, static_cast<std::uint16_t>(100 + i)));
            append(stream, frame(expect.back()));
        }
        for (int round = 0; round < 20; ++round) {
            Rig r(cfg());
            std::size_t i = 0;
            while (i < stream.size()) {
                std::size_t n = std::min<std::size_t>(1 + rng() % 40, stream.size() - i);
                r.t->push({stream.data() + i, n});
                i += n;
            }
            CHECK(r.c.poll() == 50);
            CHECK(r.drain() == expect);
        }
        Rig r(cfg());  // everything in one read
        r.t->push(stream);
        CHECK(r.c.poll() == 50);
        CHECK(r.drain() == expect);
    }
    return failures ? 1 : 0;
}
