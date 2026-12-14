#include "station_simulator.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>

#include "pump_frame.h"

namespace pump {

namespace {

constexpr std::array<std::string_view, 5> kNames{"normal", "high_pressure", "falling_level",
                                                 "silent", "rising_level"};

// splitmix64: small, fully specified PRNG.
class Rng {
public:
    explicit Rng(std::uint64_t seed) : s_(seed) {}
    std::uint64_t next() {
        std::uint64_t z = (s_ += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    // Value in [lo, hi].
    int range(int lo, int hi) {
        return lo + static_cast<int>(next() % static_cast<std::uint64_t>(hi - lo + 1));
    }

private:
    std::uint64_t s_;
};

std::uint16_t clamp16(int v) { return static_cast<std::uint16_t>(std::clamp(v, 0, 65535)); }

struct StationState {
    Rng rng;
    int level;
};

void append(std::vector<std::byte>& out, std::uint8_t addr, std::uint32_t ts, std::uint16_t flow,
            std::uint16_t pressure, std::uint16_t level, std::uint16_t current) {
    frame_t f{};
    f.address = addr;
    f.function = FRAME_FUNC_WRITE_MULTIPLE;
    f.payload_len = 14;
    auto* p = f.payload;
    p[0] = static_cast<std::uint8_t>(ts >> 24);
    p[1] = static_cast<std::uint8_t>(ts >> 16);
    p[2] = static_cast<std::uint8_t>(ts >> 8);
    p[3] = static_cast<std::uint8_t>(ts);
    auto put = [&](int i, std::uint16_t v) {
        p[i] = static_cast<std::uint8_t>(v >> 8);
        p[i + 1] = static_cast<std::uint8_t>(v & 0xFF);
    };
    put(4, flow);
    put(6, pressure);
    put(8, level);
    put(10, current);
    put(12, 0);
    std::uint8_t buf[FRAME_MAX_LEN];
    int n = frame_encode(&f, buf, sizeof buf);
    if (n <= 0) throw std::logic_error("frame_encode failed");
    for (int i = 0; i < n; ++i) out.push_back(static_cast<std::byte>(buf[i]));
}

}  // namespace

std::span<const std::string_view> scenarioNames() { return kNames; }

std::string_view scenarioName(Scenario s) { return kNames[static_cast<std::size_t>(s)]; }

std::optional<Scenario> scenarioFromName(std::string_view name) {
    for (std::size_t i = 0; i < kNames.size(); ++i)
        if (kNames[i] == name) return static_cast<Scenario>(i);
    return std::nullopt;
}

StationSimulator::StationSimulator(const SimConfig& config) : config_(config) {
    if (config_.stations < 1 || config_.stations > kSimMaxStations)
        throw std::invalid_argument("stations must be in 1..20");
    for (const auto& o : config_.overrides)
        if (o.first >= config_.stations)
            throw std::invalid_argument("scenario override index out of range");

    std::vector<StationState> st;
    for (std::size_t i = 0; i < config_.stations; ++i)
        st.push_back({Rng(config_.seed * 0x2545F4914F6CDD1Dull + i + 1), kSimStartLevelMm});

    const int step = static_cast<int>(kSimStartLevelMm / std::max<std::size_t>(config_.ticks, 1)) + 1;
    for (std::size_t t = 0; t < config_.ticks; ++t) {
        const auto ts = static_cast<std::uint32_t>(t * config_.interval_s);
        for (std::size_t i = 0; i < config_.stations; ++i) {
            Rng& r = st[i].rng;
            // Fixed draw order keeps the stream independent of the scenario branch.
            const int jf = r.range(-10, 10), jp = r.range(-20, 20), jl = r.range(-20, 20),
                      jc = r.range(-50, 50), jx = r.range(0, step / 2);
            const Scenario sc = scenarioOf(i);
            if (sc == Scenario::Silent && t >= kSimSilentFrames) continue;
            int pressure = kSimNormalPressureKpa + jp;
            int level = kSimStartLevelMm + jl;
            if (sc == Scenario::HighPressure && t >= config_.ticks / 2)
                pressure = kSimHighPressureKpa + (jp + 20) * 49 / 40;  // 700..749
            if (sc == Scenario::FallingLevel) {
                st[i].level = std::max(0, st[i].level - (step + jx));
                level = st[i].level;
            }
            if (sc == Scenario::RisingLevel) {
                st[i].level += step + jx;
                level = st[i].level;
            }
            append(bytes_, static_cast<std::uint8_t>(i + 1), ts, clamp16(300 + jf),
                   clamp16(pressure), clamp16(level), clamp16(5000 + jc));
        }
    }
}

Scenario StationSimulator::scenarioOf(std::size_t i) const {
    Scenario s = config_.default_scenario;
    for (const auto& o : config_.overrides)
        if (o.first == i) s = o.second;
    return s;
}

std::size_t StationSimulator::read(std::span<std::byte> buf) {
    const std::size_t n = std::min(buf.size(), bytes_.size() - pos_);
    std::copy_n(bytes_.begin() + static_cast<std::ptrdiff_t>(pos_), n, buf.begin());
    pos_ += n;
    return n;
}

}  // namespace pump
