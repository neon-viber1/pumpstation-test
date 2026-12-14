#include "rules_engine.hpp"

#include <cctype>
#include <charconv>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <vector>

#include "hydro_model.hpp"

namespace pump {

namespace {

const char* kindName(RuleKind k) {
    switch (k) {
        case RuleKind::PressureAbove: return "pressure_above";
        case RuleKind::LevelBelow: return "level_below";
        case RuleKind::CommsLost: return "comms_lost";
        case RuleKind::AlarmEdge: return "alarm_edge";
        case RuleKind::ForecastOverflow: return "forecast_overflow";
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

// Inflow in m3/s: derived from the level change since the previous sample
// (volume change plus outflow, never negative) when one exists, otherwise the
// rule's configured inflow_m3s.
static double estimateInflow(const Rule& r, const std::optional<double>& prev_level_m,
                             double prev_outflow_m3s, double dt_s, double level_m) {
    if (!prev_level_m || dt_s <= 0) return r.inflow_m3s;
    double q = (level_m - *prev_level_m) * r.tank_area_m2 / dt_s + prev_outflow_m3s;
    return std::max(0.0, q);
}

bool RulesEngine::forecast(std::size_t idx, const std::string& station, const StationSample& s,
                           std::int64_t now_ms) {
    const Rule& r = rules_[idx];
    if (!std::isfinite(s.level_mm) || !std::isfinite(s.flow_lpm)) return false;
    const double level = s.level_mm / 1000.0;
    const double outflow = s.flow_lpm > 0 ? s.flow_lpm / 60000.0 : 0.0;
    const bool has_high = !std::isnan(r.high_limit_m), has_low = !std::isnan(r.low_limit_m);
    std::optional<double> prev;
    double prev_out = 0, dt = 0;
    if (auto it = last_sample_.find(station); it != last_sample_.end()) {
        prev = it->second.level_m;
        prev_out = it->second.outflow_m3s;
        dt = static_cast<double>(now_ms - it->second.t_ms) / 1000.0;
    }
    // Outflow of the previous interval is what produced the observed change.
    const double inflow = estimateInflow(r, prev, prev_out, dt, level);

    auto report = [&](bool high, std::size_t step, double t_s) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.1f", t_s);
        return fire(idx, station,
                    std::string("predicted ") + (high ? "high" : "low") +
                        " level limit in " + buf + " s (step " + std::to_string(step) + ")",
                    now_ms);
    };
    if (has_high && level >= r.high_limit_m) return report(true, 0, 0.0);
    if (has_low && level <= r.low_limit_m) return report(false, 0, 0.0);

    try {
        std::vector<double> in(r.horizon_steps, inflow), out(r.horizon_steps, outflow);
        auto lv = HydroModel().forecastLevels(in, out, level, r.tank_area_m2, r.tank_height_m,
                                              r.step_s);
        for (std::size_t k = 0; k < lv.size(); ++k) {
            const double t = static_cast<double>(k + 1) * r.step_s;
            if (has_high && lv[k] >= r.high_limit_m) return report(true, k + 1, t);
            if (has_low && lv[k] <= r.low_limit_m) return report(false, k + 1, t);
        }
    } catch (const std::invalid_argument&) {
        // Non-finite or out-of-range sample data: skip this sample.
    }
    return false;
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
            case RuleKind::ForecastOverflow:
                if (forecast(i, station, s, now_ms)) ++n;
                break;
            case RuleKind::CommsLost:
            case RuleKind::AlarmEdge:
                break;
        }
    }
    // Samples with non-finite data must not become the estimation baseline.
    if (std::isfinite(s.level_mm) && std::isfinite(s.flow_lpm))
        last_sample_[station] = {now_ms, s.level_mm / 1000.0,
                                 s.flow_lpm > 0 ? s.flow_lpm / 60000.0 : 0.0};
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
    int line = 0, rule_line = 0;
    // Cross-key validation, reported against the rule's `rule=` line.
    auto check_rule = [&]() {
        if (rules.empty() || rules.back().kind != RuleKind::ForecastOverflow) return;
        const Rule& r = rules.back();
        const bool hi = !std::isnan(r.high_limit_m), lo = !std::isnan(r.low_limit_m);
        if (r.horizon_steps == 0 || r.step_s <= 0 || r.tank_area_m2 <= 0 || r.tank_height_m <= 0)
            bad(rule_line, "forecast_overflow needs horizon_steps, step_s, tank_area_m2, tank_height_m");
        if (!hi && !lo) bad(rule_line, "forecast_overflow needs high_limit or low_limit");
        if ((hi && (r.high_limit_m < 0 || r.high_limit_m > r.tank_height_m)) ||
            (lo && (r.low_limit_m < 0 || r.low_limit_m > r.tank_height_m)))
            bad(rule_line, "limits must be within [0, tank_height_m]");
        if (hi && lo && r.high_limit_m <= r.low_limit_m) bad(rule_line, "high_limit must be > low_limit");
    };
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
            check_rule();
            rules.emplace_back();
            rules.back().name = val;
            rule_line = line;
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
            else if (val == "forecast_overflow") r.kind = RuleKind::ForecastOverflow;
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
        } else if (key == "horizon_steps") {
            r.horizon_steps = parseInt<std::size_t>(val, line, key);
            if (r.horizon_steps == 0 || r.horizon_steps > 1000000)
                bad(line, "horizon_steps must be in 1..1000000");
        } else if (key == "step_s" || key == "tank_area_m2" || key == "tank_height_m") {
            double d = parseDouble(val, line, key);
            if (d <= 0) bad(line, key + " must be > 0");
            (key == "step_s" ? r.step_s : key == "tank_area_m2" ? r.tank_area_m2
                                                                 : r.tank_height_m) = d;
        } else if (key == "high_limit") {
            r.high_limit_m = parseDouble(val, line, key);
        } else if (key == "low_limit") {
            r.low_limit_m = parseDouble(val, line, key);
        } else if (key == "inflow_m3s") {
            r.inflow_m3s = parseDouble(val, line, key);
            if (r.inflow_m3s < 0) bad(line, "inflow_m3s must be >= 0");
        } else if (key == "station") {
            r.station = val;
        } else {
            bad(line, "unknown key '" + key + "'");
        }
    }
    check_rule();
    return rules;
}

}  // namespace pump
