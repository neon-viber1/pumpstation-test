#include "demo_pipeline.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <sstream>
#include <tuple>
#include <vector>

#include "frame_collector.hpp"
#include "rules_engine.hpp"

namespace pump {

SimConfig demoSimConfig() {
    SimConfig c;
    c.seed = 2024;
    c.stations = kDemoStations;
    c.interval_s = 1;
    c.ticks = kDemoTicks;
    c.default_scenario = Scenario::Normal;
    c.overrides = {{1, Scenario::HighPressure}, {2, Scenario::RisingLevel}, {3, Scenario::Silent}};
    return c;
}

std::string demoRulesConfig() {
    return "rule=high_pressure\n"
           "kind=pressure_above\n"
           "threshold=650\n"
           "samples=2\n"
           "cooldown_ms=3600000\n"
           "\n"
           "rule=station_silent\n"
           "kind=comms_lost\n"
           "timeout_ms=3000\n"
           "cooldown_ms=3600000\n"
           "\n"
           "rule=tank_overflow_forecast\n"
           "kind=forecast_overflow\n"
           "horizon_steps=5\n"
           "step_s=1\n"
           "tank_area_m2=1\n"
           "tank_height_m=6\n"
           "high_limit=4\n"
           "cooldown_ms=3600000\n";
}

int runDemoPipeline(EventLog& log) {
    const SimConfig cfg = demoSimConfig();
    struct Item {
        std::uint32_t t;
        std::size_t station;
        Sample sample;
    };
    std::vector<Item> items;
    struct Edge {
        std::uint32_t t;
        std::size_t station;
        AlarmEdge edge;
    };
    std::vector<Edge> edges;
    for (std::size_t i = 0; i < cfg.stations; ++i) {
        CollectorConfig cc;
        cc.address = static_cast<std::uint8_t>(i + 1);
        cc.high_pressure_kpa = {600, 20, 1};
        FrameCollector fc(std::make_unique<StationSimulator>(cfg), cc);
        fc.poll();
        while (auto s = fc.nextSample()) items.push_back({s->timestamp_s, i + 1, *s});
        while (auto e = fc.nextAlarmEdge()) edges.push_back({e->timestamp_s, i + 1, *e});
    }
    std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
        return std::tie(a.t, a.station) < std::tie(b.t, b.station);
    });
    std::stable_sort(edges.begin(), edges.end(),
                     [](const Edge& a, const Edge& b) { return a.t < b.t; });

    std::istringstream rules_text(demoRulesConfig());
    RulesEngine engine(log, RulesEngine::loadRules(rules_text));

    int events = 0;
    std::size_t ei = 0;
    for (std::size_t k = 0; k < items.size();) {
        const std::uint32_t t = items[k].t;
        const std::int64_t now_ms = static_cast<std::int64_t>(t) * 1000;
        for (; k < items.size() && items[k].t == t; ++k) {
            const Sample& s = items[k].sample;
            const std::string id = std::to_string(items[k].station);
            events += engine.onSample(id, {static_cast<double>(s.pressure_kpa),
                                           static_cast<double>(s.level_mm),
                                           static_cast<double>(s.flow_lpm)},
                                      now_ms);
        }
        for (; ei < edges.size() && edges[ei].t <= t; ++ei) {
            const AlarmEdge& e = edges[ei].edge;
            events += engine.onAlarmEdge(std::to_string(edges[ei].station),
                                         static_cast<std::uint32_t>(e.alarm),
                                         e.kind == AlarmEdgeKind::Raised, now_ms);
        }
        events += engine.tick(now_ms);
    }
    return events;
}

}  // namespace pump
