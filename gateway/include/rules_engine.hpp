#ifndef PUMP_RULES_ENGINE_HPP
#define PUMP_RULES_ENGINE_HPP

#include <cstdint>
#include <filesystem>
#include <istream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "event_log.hpp"

namespace pump {

enum class RuleKind {
    PressureAbove,  // pressure_kpa > threshold for `samples` consecutive samples
    LevelBelow,     // level_mm < threshold
    CommsLost,      // no sample for more than timeout_ms (checked by tick())
    AlarmEdge       // raised device alarm edge intersecting alarm_mask
};

struct Rule {
    std::string name;
    RuleKind kind = RuleKind::PressureAbove;
    bool enabled = true;
    double threshold = 0;
    unsigned samples = 1;
    std::int64_t timeout_ms = 0;
    std::uint32_t alarm_mask = 0;
    std::int64_t cooldown_ms = 0;
    std::string station;  // empty = any station
};

struct StationSample {
    double pressure_kpa = 0;
    double level_mm = 0;
};

// Evaluates rules and appends matching events to the EventLog (no in-memory
// event list). The log must outlive the engine.
class RulesEngine {
public:
    RulesEngine(EventLog& log, std::vector<Rule> rules);

    // Each returns the number of events appended.
    int onSample(const std::string& station, const StationSample& sample, std::int64_t now_ms);
    int onAlarmEdge(const std::string& station, std::uint32_t mask, bool raised,
                    std::int64_t now_ms);
    int tick(std::int64_t now_ms);

    // Returns false for an unknown rule name. Changing state resets counters.
    bool setEnabled(const std::string& name, bool enabled);
    bool isEnabled(const std::string& name) const;

    // Read-only view of the configured rules (current enabled state included).
    const std::vector<Rule>& rules() const noexcept { return rules_; }

    // key=value rules; a new rule starts at "rule=<name>". Throws
    // std::invalid_argument (with line number) on malformed input.
    static std::vector<Rule> loadRules(std::istream& in);
    static std::vector<Rule> loadRules(const std::filesystem::path& path);

private:
    struct State {
        unsigned consecutive = 0;
        bool fired = false;
        std::int64_t last_fired_ms = 0;
    };
    using Key = std::pair<std::size_t, std::string>;

    bool applies(const Rule& r, const std::string& station) const;
    bool fire(std::size_t idx, const std::string& station, const std::string& message,
              std::int64_t now_ms);

    EventLog& log_;
    std::vector<Rule> rules_;
    std::map<Key, State> state_;
    std::map<std::string, std::int64_t> last_seen_;
};

}  // namespace pump

#endif
