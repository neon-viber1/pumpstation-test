#ifndef PUMP_PUMPCTL_HPP
#define PUMP_PUMPCTL_HPP

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "rules_engine.hpp"

namespace pump {

struct CliResult {
    int exit_code = 0;
    std::string output;
};

// Latest sample and alarm state of one station.
struct StationSnapshot {
    std::string station;
    std::uint32_t timestamp_s = 0;
    std::uint32_t flow_lpm = 0;
    std::uint32_t pressure_kpa = 0;
    std::uint32_t level_mm = 0;
    std::uint32_t motor_current_ma = 0;
    std::uint32_t flags = 0;
    std::uint32_t alarm_mask = 0;
};

struct CliContext {
    std::filesystem::path event_log;                // read-only
    std::vector<StationSnapshot> snapshot;          // in-memory snapshot
    std::filesystem::path snapshot_file;            // used when non-empty
    RulesEngine* rules = nullptr;                   // may be null
};

using Args = std::vector<std::string>;

const char* usageText();

// Parses a snapshot file (see gateway/README.md). Throws std::invalid_argument
// with the line number on malformed input.
std::vector<StationSnapshot> parseSnapshot(std::istream& in);

// args excludes the program name. Never throws, never writes the event log.
CliResult runPumpctl(const Args& args, CliContext& ctx);
CliResult cmdStatus(const Args& args, const CliContext& ctx);
CliResult cmdEvents(const Args& args, const CliContext& ctx);
CliResult cmdRules(const Args& args, CliContext& ctx);

}  // namespace pump

#endif
