#include "rules_engine.hpp"

#include <cctype>
#include <charconv>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace pump {

namespace {

const char* kindName(RuleKind k) {
    switch (k) {
        case RuleKind::PressureAbove: return "pressure_above";
        case RuleKind::LevelBelow: return "level_below";
        case RuleKind::CommsLost: return "comms_lost";
        case RuleKind::AlarmEdge: return "alarm_edge";
    }
    return "rule";
}

std::string trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

[[noreturn]] void bad(int line, const std::string& what) {
    throw std::invalid_argument("rules config line " + std::to_string(line) + ": " + what);
}

template <class T>
T parseInt(const std::string& v, int line, const std::string& key, int base = 10) {
    T out{};
    const char* b = v.data();
    const char* e = b + v.size();
    if (base == 16 && v.size() > 2 && v[0] == '0' && (v[1] == 'x' || v[1] == 'X')) b += 2;
    auto [p, ec] = std::from_chars(b, e, out, base);
    if (b == e || ec != std::errc() || p != e) bad(line, "invalid value for " + key);
    return out;
}

double parseDouble(const std::string& v, int line, const std::string& key) {
    std::size_t used = 0;
    double d = 0;
    try {
        d = std::stod(v, &used);
    } catch (const std::exception&) {
        bad(line, "invalid value for " + key);
    }
    if (used != v.size() || !std::isfinite(d)) bad(line, "invalid value for " + key);
    return d;
}

}  // namespace

RulesEngine::RulesEngine(EventLog& log, std::vector<Rule> rules)
    : log_(log), rules_(std::move(rules)) {}

bool RulesEngine::applies(const Rule& r, const std::string& station) const {
    return r.enabled && (r.station.empty() || r.station == station);
}

bool RulesEngine::fire(std::size_t idx, const std::string& station, const std::string& message,
                       std::int64_t now_ms) {
    const Rule& r = rules_[idx];
    State& st = state_[{idx, station}];
    if (st.fired && now_ms - st.last_fired_ms < r.cooldown_ms) return false;
    log_.append(now_ms, station, kindName(r.kind), r.name + ": " + message);
    st.fired = true;
    st.last_fired_ms = now_ms;
    return true;
}

int RulesEngine::onSample(const std::string& station, const StationSample& s,
                          std::int64_t now_ms) {
    last_seen_[station] = now_ms;
    int n = 0;
    for (std::size_t i = 0; i < rules_.size(); ++i) {
        const Rule& r = rules_[i];
        if (!applies(r, station)) continue;
        switch (r.kind) {
            case RuleKind::PressureAbove: {
                State& st = state_[{i, station}];
                if (s.pressure_kpa > r.threshold) {
                    if (++st.consecutive >= r.samples &&
                        fire(i, station,
                             "pressure " + std::to_string(s.pressure_kpa) + " kPa above " +
                                 std::to_string(r.threshold),
                             now_ms))
                        ++n;
                } else {
                    st.consecutive = 0;
                }
                break;
            }
            case RuleKind::LevelBelow:
                if (s.level_mm < r.threshold &&
                    fire(i, station,
                         "level " + std::to_string(s.level_mm) + " mm below " +
                             std::to_string(r.threshold),
                         now_ms))
                    ++n;
                break;
            case RuleKind::CommsLost:
            case RuleKind::AlarmEdge:
                break;
        }
    }
    return n;
}

int RulesEngine::onAlarmEdge(const std::string& station, std::uint32_t mask, bool raised,
                             std::int64_t now_ms) {
    if (!raised) return 0;
    int n = 0;
    for (std::size_t i = 0; i < rules_.size(); ++i) {
        const Rule& r = rules_[i];
        if (r.kind != RuleKind::AlarmEdge || !applies(r, station)) continue;
        if ((mask & r.alarm_mask) == 0) continue;
        if (fire(i, station, "alarm raised, mask " + std::to_string(mask & r.alarm_mask),
                 now_ms))
            ++n;
    }
    return n;
}

int RulesEngine::tick(std::int64_t now_ms) {
    int n = 0;
    for (std::size_t i = 0; i < rules_.size(); ++i) {
        const Rule& r = rules_[i];
        if (r.kind != RuleKind::CommsLost || !r.enabled) continue;
        for (const auto& [station, seen] : last_seen_) {
            if (!r.station.empty() && r.station != station) continue;
            if (now_ms - seen > r.timeout_ms &&
                fire(i, station, "no frames for " + std::to_string(now_ms - seen) + " ms",
                     now_ms))
                ++n;
        }
    }
    return n;
}

bool RulesEngine::setEnabled(const std::string& name, bool enabled) {
    bool found = false;
    for (std::size_t i = 0; i < rules_.size(); ++i) {
        if (rules_[i].name != name) continue;
        found = true;
        rules_[i].enabled = enabled;
        // Drop counters; keep cooldown history so toggling cannot bypass it.
        for (auto& [k, st] : state_)
            if (k.first == i) st.consecutive = 0;
    }
    return found;
}

bool RulesEngine::isEnabled(const std::string& name) const {
    for (const auto& r : rules_)
        if (r.name == name) return r.enabled;
    return false;
}

std::vector<Rule> RulesEngine::loadRules(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in) throw std::invalid_argument("cannot open rules config: " + path.string());
    return loadRules(in);
}

std::vector<Rule> RulesEngine::loadRules(std::istream& in) {
    std::vector<Rule> rules;
    std::string raw;
    int line = 0;
    while (std::getline(in, raw)) {
        ++line;
        std::string text = trim(raw);
        if (text.empty() || text[0] == '#') continue;
        auto eq = text.find('=');
        if (eq == std::string::npos) bad(line, "expected key=value");
        std::string key = trim(text.substr(0, eq));
        std::string val = trim(text.substr(eq + 1));
        if (key == "rule") {
            if (val.empty()) bad(line, "missing value for rule");
            rules.emplace_back();
            rules.back().name = val;
            continue;
        }
        if (rules.empty()) bad(line, "key before first rule=");
        Rule& r = rules.back();
        if (key != "station" && val.empty()) bad(line, "missing value for " + key);
        if (key == "kind") {
            if (val == "pressure_above") r.kind = RuleKind::PressureAbove;
            else if (val == "level_below") r.kind = RuleKind::LevelBelow;
            else if (val == "comms_lost") r.kind = RuleKind::CommsLost;
            else if (val == "alarm_edge") r.kind = RuleKind::AlarmEdge;
            else bad(line, "unknown kind '" + val + "'");
        } else if (key == "enabled") {
            if (val == "true" || val == "1") r.enabled = true;
            else if (val == "false" || val == "0") r.enabled = false;
            else bad(line, "invalid value for enabled");
        } else if (key == "threshold") {
            r.threshold = parseDouble(val, line, key);
        } else if (key == "samples") {
            r.samples = parseInt<unsigned>(val, line, key);
            if (r.samples == 0) bad(line, "samples must be >= 1");
        } else if (key == "timeout_ms") {
            r.timeout_ms = parseInt<std::int64_t>(val, line, key);
        } else if (key == "cooldown_ms") {
            r.cooldown_ms = parseInt<std::int64_t>(val, line, key);
        } else if (key == "alarm_mask") {
            r.alarm_mask = parseInt<std::uint32_t>(val, line, key, 16);
        } else if (key == "station") {
            r.station = val;
        } else {
            bad(line, "unknown key '" + key + "'");
        }
    }
    return rules;
}

}  // namespace pump
