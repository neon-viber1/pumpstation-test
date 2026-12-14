#ifndef PUMP_DEMO_PIPELINE_HPP
#define PUMP_DEMO_PIPELINE_HPP

#include <cstddef>
#include <string>

#include "event_log.hpp"
#include "station_simulator.hpp"

namespace pump {

// Scripted four-station scenario shared by the pump_demo executable and the
// end-to-end tests. Stations (addresses 1..4): normal, high_pressure,
// rising_level, silent. 10 ticks, one second apart, fixed seed.
inline constexpr std::size_t kDemoStations = 4;
inline constexpr std::size_t kDemoTicks = 10;

SimConfig demoSimConfig();

// Rules for the scenario (key=value text understood by RulesEngine::loadRules):
// pressure_above, comms_lost and forecast_overflow.
std::string demoRulesConfig();

// Runs simulator -> FrameCollector (one per station) -> RulesEngine -> `log`.
// Samples are replayed in timestamp order with now_ms = timestamp_s * 1000 and
// the engine is ticked after each timestamp, so no wall clock is used.
// Returns the number of events appended.
int runDemoPipeline(EventLog& log);

}  // namespace pump

#endif
