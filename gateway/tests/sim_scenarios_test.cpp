#include <cstdio>
#include <filesystem>
#include <memory>
#include <vector>

#include "event_log.hpp"
#include "frame_collector.hpp"
#include "pump_frame.h"
#include "rules_engine.hpp"
#include "station_simulator.hpp"

using namespace pump;

static int failures;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static CollectorConfig limits(std::uint8_t addr) {
    CollectorConfig c;
    c.address = addr;
    c.high_pressure_kpa = {600, 20, 1};
    c.low_level_mm = {500, 20, 1};
    return c;
}

struct Result {
    std::vector<Sample> samples;
    std::vector<AlarmEdge> edges;
    AlarmMask state;
};

// Runs one collector (for `addr`) over the simulator stream.
static Result run(const SimConfig& cfg, std::uint8_t addr) {
    FrameCollector fc(std::make_unique<StationSimulator>(cfg), limits(addr));
    fc.poll();
    Result r;
    while (auto s = fc.nextSample()) r.samples.push_back(*s);
    while (auto e = fc.nextAlarmEdge()) r.edges.push_back(*e);
    r.state = fc.alarmState();
    return r;
}

int main() {
    SimConfig c;
    c.seed = 7;
    c.stations = 3;
    c.ticks = 20;

    // normal
    for (std::uint8_t a = 1; a <= 3; ++a) {
        auto r = run(c, a);
        CHECK(r.samples.size() == 20);
        CHECK(r.edges.empty());
        CHECK(!r.state.any());
        for (std::size_t i = 0; i < r.samples.size(); ++i) CHECK(r.samples[i].timestamp_s == i);
    }

    // high pressure
    c.default_scenario = Scenario::HighPressure;
    {
        auto r = run(c, 2);
        CHECK(r.samples.size() == 20);
        CHECK(!r.edges.empty());
        CHECK(r.edges[0].alarm == Alarm::HighPressure && r.edges[0].kind == AlarmEdgeKind::Raised);
        CHECK(r.edges[0].timestamp_s >= 10);
        CHECK(r.state.test(Alarm::HighPressure));
    }

    // falling level
    c.default_scenario = Scenario::FallingLevel;
    {
        auto r = run(c, 3);
        CHECK(r.samples.size() == 20);
        for (std::size_t i = 1; i < r.samples.size(); ++i)
            CHECK(r.samples[i].level_mm <= r.samples[i - 1].level_mm);
        CHECK(r.samples.back().level_mm < 500);
        CHECK(r.state.test(Alarm::LowLevel));
    }

    // rising level
    c.default_scenario = Scenario::RisingLevel;
    {
        auto r = run(c, 3);
        CHECK(r.samples.size() == 20);
        for (std::size_t i = 1; i < r.samples.size(); ++i)
            CHECK(r.samples[i].level_mm > r.samples[i - 1].level_mm);
        CHECK(r.samples.back().level_mm > 2 * kSimStartLevelMm);
    }

    // silent + comms_lost
    c.default_scenario = Scenario::Silent;
    {
        auto r = run(c, 1);
        CHECK(r.samples.size() == kSimSilentFrames);
        auto path = std::filesystem::temp_directory_path() / "sim_scenarios_events.log";
        std::filesystem::remove(path);
        {
            auto log = EventLog::open(path);
            Rule rule;
            rule.name = "comms";
            rule.kind = RuleKind::CommsLost;
            rule.timeout_ms = 1000;
            RulesEngine eng(log, {rule});
            for (const auto& smp : r.samples)
                eng.onSample("st1", {double(smp.pressure_kpa), double(smp.level_mm)},
                             std::int64_t(smp.timestamp_s) * 1000);
            CHECK(eng.tick(1500) == 0);
            CHECK(eng.tick(5000) == 1);
        }
        std::filesystem::remove(path);
    }

    // mixed scenarios and address coverage with 20 stations
    SimConfig m;
    m.seed = 3;
    m.stations = 20;
    m.ticks = 20;
    m.overrides = {{1, Scenario::HighPressure}, {2, Scenario::Silent}};
    StationSimulator sim(m);
    CHECK(sim.scenarioOf(0) == Scenario::Normal && sim.scenarioOf(2) == Scenario::Silent);
    std::vector<std::size_t> count(21, 0);
    const auto& b = sim.bytes();
    for (std::size_t pos = 0; pos < b.size(); pos += 18) {  // 2 + 14 + 2 bytes
        std::uint8_t raw[18];
        for (std::size_t i = 0; i < 18; ++i) raw[i] = static_cast<std::uint8_t>(b[pos + i]);
        frame_t f;
        CHECK(frame_decode(raw, 18, &f) == FRAME_OK);
        CHECK(f.function == 0x10 && f.payload_len == 14);
        ++count[f.address];
    }
    CHECK(b.size() % 18 == 0);
    for (std::size_t a = 1; a <= 20; ++a) CHECK(count[a] == (a == 3 ? kSimSilentFrames : 20u));
    CHECK(run(m, 2).state.test(Alarm::HighPressure));
    CHECK(!run(m, 1).state.any());
    return failures ? 1 : 0;
}
