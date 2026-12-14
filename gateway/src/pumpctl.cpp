#include "pumpctl.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <exception>
#include <fstream>
#include <istream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <cstdlib>

#include "event_log.hpp"

namespace pump {

namespace {

const char* kindText(RuleKind k) {
    switch (k) {
        case RuleKind::PressureAbove: return "pressure_above";
        case RuleKind::LevelBelow: return "level_below";
        case RuleKind::CommsLost: return "comms_lost";
        case RuleKind::AlarmEdge: return "alarm_edge";
        case RuleKind::ForecastOverflow: return "forecast_overflow";
    }
    return "unknown";
}

CliResult usageError(const std::string& msg) {
    std::string out;
    if (!msg.empty()) out = "pumpctl: " + msg + "\n";
    out += usageText();
    return {2, out};
}

// Escapes control characters so output stays one line per record.
std::string sanitize(const std::string& s) {
    std::string out;
    for (const char ch : s) {
        const auto c = static_cast<unsigned char>(ch);
        if (c == '\t') out += "\\t";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\\') out += "\\\\";
        else if (c < 0x20 || c == 0x7f) {
            char buf[8];
            std::snprintf(buf, sizeof buf, "\\x%02x", c);
            out += buf;
        } else out += static_cast<char>(c);
    }
    return out;
}

std::optional<std::uint64_t> parseU64(const std::string& s) {
    if (s.empty()) return std::nullopt;
    std::uint64_t v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return std::nullopt;
        unsigned d = static_cast<unsigned>(c - '0');
        if (v > (UINT64_MAX - d) / 10) return std::nullopt;
        v = v * 10 + d;
    }
    return v;
}

std::string hex(std::uint32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "0x%04x", v);
    return buf;
}

}  // namespace

const char* usageText() {
    return "usage: pumpctl [--log PATH] [--snapshot PATH] [--rules PATH] <command> [args]\n"
           "commands:\n"
           "  status                          latest sample and alarm state per station\n"
           "  events [--since N] [--station ID]\n"
           "                                  list events with sequence number > N\n"
           "                                  (N is an unsigned decimal; exclusive)\n"
           "  rules list                      list rules and their state\n"
           "  rules enable <name>             enable a rule (this process only)\n"
           "  rules disable <name>            disable a rule (this process only)\n"
           "  help                            show this text\n";
}

std::vector<StationSnapshot> parseSnapshot(std::istream& in) {
    std::vector<StationSnapshot> out;
    std::string raw;
    int line = 0;
    auto bad = [&](const std::string& why) {
        throw std::invalid_argument("snapshot line " + std::to_string(line) + ": " + why);
    };
    while (std::getline(in, raw)) {
        ++line;
        std::istringstream ss(raw);
        std::string tok;
        StationSnapshot s;
        bool any = false, hasStation = false;
        while (ss >> tok) {
            if (!any && tok[0] == '#') break;
            any = true;
            auto eq = tok.find('=');
            if (eq == std::string::npos || eq == 0) bad("expected key=value, got '" + tok + "'");
            std::string key = tok.substr(0, eq), val = tok.substr(eq + 1);
            if (key == "station") {
                if (val.empty()) bad("empty station");
                s.station = val;
                hasStation = true;
                continue;
            }
            std::uint32_t* f = nullptr;
            int base = 10;
            if (key == "timestamp_s") f = &s.timestamp_s;
            else if (key == "flow_lpm") f = &s.flow_lpm;
            else if (key == "pressure_kpa") f = &s.pressure_kpa;
            else if (key == "level_mm") f = &s.level_mm;
            else if (key == "motor_current_ma") f = &s.motor_current_ma;
            else if (key == "flags") f = &s.flags;
            else if (key == "alarm_mask") { f = &s.alarm_mask; base = 16; }
            else bad("unknown key '" + key + "'");
            if (val.empty() || val.find_first_not_of(base == 16 ? "0123456789abcdefABCDEF"
                                                                : "0123456789") != std::string::npos
                || val.size() > 10)
                bad("invalid value for " + key);
            errno = 0;
            unsigned long long v = std::strtoull(val.c_str(), nullptr, base);
            if (v > UINT32_MAX) bad("value out of range for " + key);
            *f = static_cast<std::uint32_t>(v);
        }
        if (!any) continue;
        if (!hasStation) bad("missing station");
        out.push_back(s);
    }
    return out;
}

CliResult cmdStatus(const Args& args, const CliContext& ctx) {
    if (!args.empty()) return usageError("status takes no arguments");
    std::vector<StationSnapshot> snap = ctx.snapshot;
    if (!ctx.snapshot_file.empty()) {
        std::ifstream in(ctx.snapshot_file);
        if (!in) return {1, "pumpctl: cannot open snapshot: " + ctx.snapshot_file.string() + "\n"};
        try {
            snap = parseSnapshot(in);
        } catch (const std::exception& e) {
            return {1, std::string("pumpctl: ") + e.what() + "\n"};
        }
    }
    if (snap.empty()) return {0, "no stations\n"};
    // Later entries for the same station replace earlier ones.
    std::vector<StationSnapshot> latest;
    for (const auto& s : snap) {
        auto it = std::find_if(latest.begin(), latest.end(),
                               [&](const StationSnapshot& x) { return x.station == s.station; });
        if (it == latest.end()) latest.push_back(s);
        else *it = s;
    }
    std::sort(latest.begin(), latest.end(),
              [](const StationSnapshot& a, const StationSnapshot& b) { return a.station < b.station; });
    std::string out;
    for (const auto& s : latest) {
        out += sanitize(s.station) + " t=" + std::to_string(s.timestamp_s) +
               " flow_lpm=" + std::to_string(s.flow_lpm) +
               " pressure_kpa=" + std::to_string(s.pressure_kpa) +
               " level_mm=" + std::to_string(s.level_mm) +
               " motor_current_ma=" + std::to_string(s.motor_current_ma) +
               " flags=" + std::to_string(s.flags) + " alarms=" + hex(s.alarm_mask) +
               (s.alarm_mask ? " ALARM" : " ok") + "\n";
    }
    return {0, out};
}

CliResult cmdEvents(const Args& args, const CliContext& ctx) {
    std::optional<std::uint64_t> since;
    std::optional<std::string> station;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        std::string name, value;
        bool haveValue = false;
        if (a == "--since" || a == "--station") {
            name = a;
            if (i + 1 >= args.size()) return usageError("missing value for " + a);
            value = args[++i];
            haveValue = true;
        } else if (a.rfind("--since=", 0) == 0) {
            name = "--since"; value = a.substr(8); haveValue = true;
        } else if (a.rfind("--station=", 0) == 0) {
            name = "--station"; value = a.substr(10); haveValue = true;
        } else {
            return usageError("unknown option: " + a);
        }
        (void)haveValue;
        if (name == "--since") {
            if (since) return usageError("--since given more than once");
            auto v = parseU64(value);
            if (!v) return usageError("invalid --since value: " + value);
            since = v;
        } else {
            if (station) return usageError("--station given more than once");
            if (value.empty()) return usageError("empty --station value");
            station = value;
        }
    }
    ReadResult rr;
    try {
        if (ctx.event_log.empty() || !std::filesystem::is_regular_file(ctx.event_log))
            return {1, "pumpctl: cannot read event log: " + ctx.event_log.string() + "\n"};
        rr = EventLog::read(ctx.event_log);
    } catch (const std::exception& e) {
        return {1, std::string("pumpctl: cannot read event log: ") + e.what() + "\n"};
    }
    std::string out;
    for (const auto& r : rr.records) {
        if (since && r.sequence <= *since) continue;
        if (station && r.station_id != *station) continue;
        out += std::to_string(r.sequence) + "\t" + std::to_string(r.timestamp_ms) + "\t" +
               sanitize(r.station_id) + "\t" + sanitize(r.type) + "\t" + sanitize(r.message) + "\n";
    }
    return {0, out};
}

CliResult cmdRules(const Args& args, CliContext& ctx) {
    if (args.empty()) return usageError("rules needs an action");
    const std::string& act = args[0];
    if (act == "list") {
        if (args.size() != 1) return usageError("rules list takes no arguments");
        std::string out;
        if (ctx.rules)
            for (const auto& r : ctx.rules->rules())
                out += sanitize(r.name) + "\t" + kindText(r.kind) + "\t" +
                       (r.enabled ? "enabled" : "disabled") + "\n";
        return {0, out};
    }
    if (act == "enable" || act == "disable") {
        if (args.size() != 2) return usageError("rules " + act + " needs exactly one rule name");
        if (!ctx.rules || !ctx.rules->setEnabled(args[1], act == "enable"))
            return {1, "unknown rule: " + sanitize(args[1]) + "\n"};
        return {0, "rule " + sanitize(args[1]) + " " + act + "d\n"};
    }
    return usageError("unknown rules action: " + act);
}

CliResult runPumpctl(const Args& args, CliContext& ctx) {
    if (args.empty()) return {0, usageText()};
    const std::string& cmd = args[0];
    Args rest(args.begin() + 1, args.end());
    if (cmd == "help" || cmd == "-h" || cmd == "--help") return {0, usageText()};
    try {
        if (cmd == "status") return cmdStatus(rest, ctx);
        if (cmd == "events") return cmdEvents(rest, ctx);
        if (cmd == "rules") return cmdRules(rest, ctx);
    } catch (const std::exception& e) {
        return {1, std::string("pumpctl: ") + e.what() + "\n"};
    }
    return usageError("unknown subcommand: " + cmd);
}

}  // namespace pump
