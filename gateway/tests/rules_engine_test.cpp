#include "rules_engine.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;
using namespace pump;

static int failures = 0;
#define CHECK(cond)                                                                \
    do {                                                                           \
        if (!(cond)) {                                                             \
            std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #cond "\n"; \
            ++failures;                                                            \
        }                                                                          \
    } while (0)

static fs::path tmpLog(const char* name) {
    fs::path d = fs::temp_directory_path() / "rules_engine_test";
    fs::create_directories(d);
    fs::path p = d / name;
    fs::remove(p);
    return p;
}
static std::size_t persisted(const fs::path& p) { return EventLog::read(p).records.size(); }
static Rule mk(const char* name, RuleKind k) {
    Rule r;
    r.name = name;
    r.kind = k;
    return r;
}
static StationSample sm(double p, double l = 1000) { return {p, l}; }

static void testPressure() {
    auto p = tmpLog("pressure.log");
    auto log = EventLog::open(p);
    Rule r = mk("hp", RuleKind::PressureAbove);
    r.threshold = 500;
    r.samples = 3;
    RulesEngine e(log, {r});
    CHECK(e.onSample("s1", sm(600), 1) == 0);
    CHECK(e.onSample("s1", sm(600), 2) == 0);
    CHECK(e.onSample("s1", sm(500), 3) == 0);  // equal to threshold: resets
    CHECK(e.onSample("s1", sm(600), 4) == 0);
    CHECK(e.onSample("s1", sm(600), 5) == 0);
    CHECK(e.onSample("s1", sm(600), 6) == 1);
    CHECK(persisted(p) == 1);
    auto rec = EventLog::read(p).records.at(0);
    CHECK(rec.station_id == "s1" && rec.type == "pressure_above" && rec.timestamp_ms == 6);
}

static void testLevel() {
    auto p = tmpLog("level.log");
    auto log = EventLog::open(p);
    Rule r = mk("ll", RuleKind::LevelBelow);
    r.threshold = 200;
    RulesEngine e(log, {r});
    CHECK(e.onSample("s1", sm(0, 200), 1) == 0);
    CHECK(e.onSample("s1", sm(0, 199), 2) == 1);
    CHECK(persisted(p) == 1);
}

static void testComms() {
    auto p = tmpLog("comms.log");
    auto log = EventLog::open(p);
    Rule r = mk("cl", RuleKind::CommsLost);
    r.timeout_ms = 1000;
    r.cooldown_ms = 10000;
    RulesEngine e(log, {r});
    CHECK(e.tick(100000) == 0);  // never seen: not monitored
    e.onSample("s1", sm(0), 1000);
    CHECK(e.tick(2000) == 0);  // exactly timeout
    CHECK(e.tick(2001) == 1);
    CHECK(e.tick(2500) == 0);  // cooldown
    e.onSample("s1", sm(0), 20000);
    CHECK(e.tick(20500) == 0);  // frame resets the silence
    CHECK(persisted(p) == 1);
}

static void testAlarm() {
    auto p = tmpLog("alarm.log");
    auto log = EventLog::open(p);
    Rule r = mk("al", RuleKind::AlarmEdge);
    r.alarm_mask = 0x01;
    RulesEngine e(log, {r});
    CHECK(e.onAlarmEdge("s1", 0x01, false, 1) == 0);
    CHECK(e.onAlarmEdge("s1", 0x02, true, 2) == 0);
    CHECK(e.onAlarmEdge("s1", 0x03, true, 3) == 1);
    CHECK(persisted(p) == 1);
}

static void testCooldown() {
    auto p = tmpLog("cooldown.log");
    auto log = EventLog::open(p);
    Rule r = mk("ll", RuleKind::LevelBelow);
    r.threshold = 200;
    r.cooldown_ms = 1000;
    RulesEngine e(log, {r});
    CHECK(e.onSample("s1", sm(0, 10), 0) == 1);
    CHECK(e.onSample("s1", sm(0, 10), 500) == 0);
    CHECK(e.onSample("s1", sm(0, 10), 999) == 0);
    CHECK(e.onSample("s2", sm(0, 10), 100) == 1);  // per station
    CHECK(e.onSample("s1", sm(0, 10), 1000) == 1);  // exactly cooldown_ms
    CHECK(persisted(p) == 3);
    Rule a = mk("al", RuleKind::AlarmEdge);
    a.alarm_mask = 1;
    a.cooldown_ms = 100;
    RulesEngine e2(log, {a});
    CHECK(e2.onAlarmEdge("s1", 1, true, 0) == 1);
    CHECK(e2.onAlarmEdge("s1", 1, true, 99) == 0);
    CHECK(e2.onAlarmEdge("s1", 1, true, 100) == 1);
    CHECK(persisted(p) == 5);
}

static void testDisabled() {
    auto p = tmpLog("disabled.log");
    auto log = EventLog::open(p);
    Rule r = mk("hp", RuleKind::PressureAbove);
    r.threshold = 500;
    r.samples = 2;
    r.enabled = false;
    RulesEngine e(log, {r});
    CHECK(!e.isEnabled("hp"));
    CHECK(e.onSample("s1", sm(600), 1) == 0);
    CHECK(e.onSample("s1", sm(600), 2) == 0);
    CHECK(persisted(p) == 0);
    CHECK(e.setEnabled("hp", true));
    CHECK(e.onSample("s1", sm(600), 3) == 0);  // counters not accumulated while disabled
    CHECK(e.onSample("s1", sm(600), 4) == 1);
    CHECK(e.setEnabled("hp", false));
    CHECK(e.onSample("s1", sm(600), 5) == 0);
    CHECK(!e.setEnabled("nope", true));
    CHECK(persisted(p) == 1);
}

static void testPersistedAfterReopen() {
    auto p = tmpLog("reopen.log");
    {
        auto log = EventLog::open(p);
        Rule r = mk("ll", RuleKind::LevelBelow);
        r.threshold = 200;
        RulesEngine e(log, {r});
        e.onSample("s1", sm(0, 1), 1);
        e.onSample("s1", sm(0, 1), 2);
    }
    auto res = EventLog::read(p);
    CHECK(res.records.size() == 2 && res.clean_end);
    CHECK(res.records[1].message.find("ll:") == 0);
}

static bool throws(const char* txt) {
    std::istringstream in(txt);
    try {
        RulesEngine::loadRules(in);
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

static void testConfig() {
    std::istringstream in(
        "# comment\n\nrule=hp\nkind=pressure_above\nthreshold=550.5\nsamples=3\n"
        "cooldown_ms=5000\nstation=s1\nrule=al\nkind=alarm_edge\nalarm_mask=0x09\n"
        "enabled=false\nrule=cl\nkind=comms_lost\ntimeout_ms=30000\n");
    auto rules = RulesEngine::loadRules(in);
    CHECK(rules.size() == 3);
    CHECK(rules[0].kind == RuleKind::PressureAbove && rules[0].threshold == 550.5 &&
          rules[0].samples == 3 && rules[0].cooldown_ms == 5000 && rules[0].station == "s1");
    CHECK(rules[1].kind == RuleKind::AlarmEdge && rules[1].alarm_mask == 0x09 && !rules[1].enabled);
    CHECK(rules[2].kind == RuleKind::CommsLost && rules[2].timeout_ms == 30000);
    CHECK(throws("rule=a\nbogus=1\n"));
    CHECK(throws("rule=a\nkind=nope\n"));
    CHECK(throws("rule=a\nthreshold=\n"));
    CHECK(throws("rule=a\nthreshold=abc\n"));
    CHECK(throws("rule=a\nsamples=0\n"));
    CHECK(throws("threshold=1\n"));
    CHECK(throws("garbage\n"));
    try {
        std::istringstream bad("rule=a\nkind=zzz\n");
        RulesEngine::loadRules(bad);
        CHECK(false);
    } catch (const std::invalid_argument& ex) {
        CHECK(std::string(ex.what()).find("line 2") != std::string::npos);
    }
}

static Rule fc(double high = 4.0, double low = std::numeric_limits<double>::quiet_NaN()) {
    Rule r = mk("fo", RuleKind::ForecastOverflow);
    r.horizon_steps = 30;
    r.step_s = 60;
    r.tank_area_m2 = 10;
    r.tank_height_m = 5;
    r.high_limit_m = high;
    r.low_limit_m = low;
    return r;
}
static std::string lastMsg(const fs::path& p) {
    auto rs = EventLog::read(p).records;
    return rs.empty() ? "" : rs.back().message;
}
static bool has(const std::string& s, const char* sub) { return s.find(sub) != std::string::npos; }

static void testForecastCrossesInKSteps() {
    auto p = tmpLog("fc_cross.log");
    auto log = EventLog::open(p);
    Rule r = fc();
    r.inflow_m3s = 0.01;  // +0.06 m/step, pump stopped: 3.0 m -> >= 4.0 m at step 17
    r.horizon_steps = 17;
    RulesEngine e(log, {r});
    CHECK(e.onSample("s1", {0, 3000, 0}, 1000) == 1);
    auto rec = EventLog::read(p).records.at(0);
    CHECK(rec.type == "forecast_overflow");
    CHECK(has(rec.message, "predicted high level limit in 1020.0 s (step 17)"));
    std::cout << rec.message << "\n";
    // One step short of the crossing: no event.
    auto p2 = tmpLog("fc_short.log");
    auto log2 = EventLog::open(p2);
    r.horizon_steps = 16;
    RulesEngine e2(log2, {r});
    CHECK(e2.onSample("s1", {0, 3000, 0}, 1000) == 0);
    CHECK(persisted(p2) == 0);
}

static void testForecastNoCrossing() {
    auto p = tmpLog("fc_none.log");
    auto log = EventLog::open(p);
    Rule r = fc();
    r.inflow_m3s = 0.001;  // +0.006 m/step, 0.18 m over the horizon
    RulesEngine e(log, {r});
    CHECK(e.onSample("s1", {0, 3000, 0}, 1000) == 0);
    // Pump running at the inflow rate: level holds (0.01 m3/s = 600 L/min).
    Rule r2 = fc();
    r2.inflow_m3s = 0.01;
    RulesEngine e2(log, {r2});
    CHECK(e2.onSample("s1", {0, 3000, 600}, 1000) == 0);
    CHECK(persisted(p) == 0);
}

static void testForecastLowAndBeyond() {
    auto p = tmpLog("fc_low.log");
    auto log = EventLog::open(p);
    Rule r = fc(4.0, 1.0);
    r.inflow_m3s = 0;
    RulesEngine e(log, {r});
    // 1200 L/min = 0.02 m3/s -> -0.12 m/step: 2.0 m -> <= 1.0 m at step 9.
    CHECK(e.onSample("s1", {0, 2000, 1200}, 1000) == 1);
    CHECK(has(lastMsg(p), "predicted low level limit in 540.0 s (step 9)"));
    // Already above the high limit: time 0.
    CHECK(e.onSample("s2", {0, 4500, 0}, 2000) == 1);
    CHECK(has(lastMsg(p), "predicted high level limit in 0.0 s (step 0)"));
}

static void testForecastEstimatesInflow() {
    auto p = tmpLog("fc_est.log");
    auto log = EventLog::open(p);
    Rule r = fc();
    r.inflow_m3s = 0;  // configured value would never cross
    RulesEngine e(log, {r});
    CHECK(e.onSample("s1", {0, 2000, 0}, 0) == 0);
    // +0.6 m in 60 s with the pump stopped -> inflow 0.1 m3/s: crosses in 3 steps.
    CHECK(e.onSample("s1", {0, 2600, 0}, 60000) == 1);
    CHECK(has(lastMsg(p), "in 180.0 s (step 3)"));
}

static void testForecastCooldownDisabledStation() {
    auto p = tmpLog("fc_cd.log");
    auto log = EventLog::open(p);
    Rule r = fc();
    r.inflow_m3s = 0.01;
    r.cooldown_ms = 5000;
    r.station = "s1";
    RulesEngine e(log, {r});
    CHECK(e.onSample("s2", {0, 3000, 0}, 1000) == 0);  // other station
    CHECK(e.onSample("s1", {0, 3000, 0}, 1000) == 1);
    CHECK(e.onSample("s1", {0, 3001, 0}, 2000) == 0);  // cooldown (1 mm/s = 0.01 m3/s)
    CHECK(e.onSample("s1", {0, 3006, 0}, 7000) == 1);
    e.setEnabled("fo", false);
    CHECK(e.onSample("s1", {0, 3000, 0}, 20000) == 0);
    CHECK(persisted(p) == 2);
    // Non-finite sample data is skipped, not thrown.
    e.setEnabled("fo", true);
    CHECK(e.onSample("s1", {0, std::nan(""), 0}, 30000) == 0);
    // NaN flow from a "running" pump must not be read as a stopped pump.
    CHECK(e.onSample("s1", {0, 3000, std::nan("")}, 40000) == 0);
    CHECK(e.onSample("s1", {0, 3000, HUGE_VAL}, 41000) == 0);
}

static void testForecastBadSampleKeepsHistory() {
    auto p = tmpLog("fc_hist.log");
    auto log = EventLog::open(p);
    Rule r = fc();
    r.inflow_m3s = 0.01;  // configured inflow crosses; a NaN-derived estimate (0) would not
    RulesEngine e(log, {r});
    CHECK(e.onSample("s1", {0, std::nan(""), 0}, 1000) == 0);
    CHECK(e.onSample("s1", {0, 3000, 0}, 2000) == 1);  // first valid sample: configured inflow
    CHECK(persisted(p) == 1);
    // NaN flow, fresh engine: skipped rather than treated as a stopped pump.
    auto p2 = tmpLog("fc_nanflow.log");
    auto log2 = EventLog::open(p2);
    RulesEngine e2(log2, {r});
    CHECK(e2.onSample("s1", {0, 3000, std::nan("")}, 1000) == 0);
    CHECK(persisted(p2) == 0);
    CHECK(e2.onSample("s1", {0, 3000, 0}, 2000) == 1);
}

static void testForecastConfig() {
    std::istringstream in(
        "rule=fo\nkind=forecast_overflow\nhorizon_steps=30\nstep_s=60\n"
        "tank_area_m2=10\ntank_height_m=5\nhigh_limit=4\nlow_limit=0.5\ninflow_m3s=0.01\n");
    auto rules = RulesEngine::loadRules(in);
    CHECK(rules.size() == 1 && rules[0].kind == RuleKind::ForecastOverflow);
    CHECK(rules[0].horizon_steps == 30 && rules[0].step_s == 60 && rules[0].high_limit_m == 4 &&
          rules[0].low_limit_m == 0.5 && rules[0].inflow_m3s == 0.01);
    const std::string base =
        "rule=fo\nkind=forecast_overflow\nhorizon_steps=30\nstep_s=60\n"
        "tank_area_m2=10\ntank_height_m=5\n";
    CHECK(!throws((base + "high_limit=4\n").c_str()));
    CHECK(throws(base.c_str()));                                  // no limit
    CHECK(throws((base + "high_limit=6\n").c_str()));            // above height
    CHECK(throws((base + "low_limit=-1\n").c_str()));
    CHECK(throws((base + "high_limit=1\nlow_limit=2\n").c_str()));
    CHECK(throws("rule=fo\nkind=forecast_overflow\nhigh_limit=4\n"));  // missing keys
    CHECK(throws("rule=fo\nhorizon_steps=0\n"));
    CHECK(throws("rule=fo\nstep_s=-1\n"));
    CHECK(throws("rule=fo\ntank_area_m2=0\n"));
    try {
        std::istringstream bad("rule=fo\nkind=forecast_overflow\nhorizon_steps=0\n");
        RulesEngine::loadRules(bad);
        CHECK(false);
    } catch (const std::invalid_argument& ex) {
        CHECK(has(ex.what(), "line 3"));
    }
}

int main() {
    testPressure();
    testLevel();
    testComms();
    testAlarm();
    testCooldown();
    testDisabled();
    testPersistedAfterReopen();
    testConfig();
    testForecastCrossesInKSteps();
    testForecastNoCrossing();
    testForecastLowAndBeyond();
    testForecastEstimatesInflow();
    testForecastCooldownDisabledStation();
    testForecastBadSampleKeepsHistory();
    testForecastConfig();
    if (failures) return 1;
    std::cout << "rules_engine_test: all passed\n";
    return 0;
}
