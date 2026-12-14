#include "rules_engine.hpp"

#include <iostream>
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

int main() {
    testPressure();
    testLevel();
    testComms();
    testAlarm();
    testCooldown();
    testDisabled();
    testPersistedAfterReopen();
    testConfig();
    if (failures) return 1;
    std::cout << "rules_engine_test: all passed\n";
    return 0;
}
