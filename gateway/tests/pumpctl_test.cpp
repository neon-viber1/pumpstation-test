#include "pumpctl.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>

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

static fs::path tmp(const char* name) {
    fs::path d = fs::temp_directory_path() / "pumpctl_test";
    fs::create_directories(d);
    fs::path p = d / name;
    fs::remove(p);
    return p;
}
static std::string slurp(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
static fs::path makeLog(const char* name) {
    auto p = tmp(name);
    auto log = EventLog::open(p);
    log.append(100, "st1", "pressure_above", "hp: high");
    log.append(200, "st2", "level_below", "lo: low");
    log.append(300, "st1", "alarm_edge", "ae: raised");
    log.append(400, "st2", "comms_lost", "cl: lost");
    log.append(500, "st1", "pressure_above", "tab\there");
    return p;
}
static CliResult run(CliContext& c, Args a) { return runPumpctl(a, c); }
static int lines(const std::string& s) {
    int n = 0;
    for (char ch : s) n += ch == '\n';
    return n;
}
static bool has(const std::string& s, const std::string& t) { return s.find(t) != std::string::npos; }
static bool hasSeq(const std::string& out, int seq) {
    return out.rfind(std::to_string(seq) + "\t", 0) == 0 || has(out, "\n" + std::to_string(seq) + "\t");
}

static void testEvents() {
    CliContext c;
    c.event_log = makeLog("ev.log");
    std::string before = slurp(c.event_log);
    auto r = run(c, {"events"});
    CHECK(r.exit_code == 0 && lines(r.output) == 5);
    CHECK(has(r.output, "tab\\there"));
    r = run(c, {"events", "--since", "2"});
    CHECK(r.exit_code == 0 && lines(r.output) == 3 && !hasSeq(r.output, 2) &&
          hasSeq(r.output, 3) && hasSeq(r.output, 4) && hasSeq(r.output, 5));
    CHECK(run(c, {"events", "--since", "5"}).output.empty());
    CHECK(run(c, {"events", "--since", "5"}).exit_code == 0);
    CHECK(lines(run(c, {"events", "--since", "0"}).output) == 5);
    r = run(c, {"events", "--since=3"});
    CHECK(lines(r.output) == 2 && hasSeq(r.output, 4));
    r = run(c, {"events", "--station", "st2"});
    CHECK(lines(r.output) == 2 && !has(r.output, "st1"));
    r = run(c, {"events", "--station=st2", "--since", "2"});
    CHECK(lines(r.output) == 1 && hasSeq(r.output, 4));
    CHECK(run(c, {"events", "--station", "nope"}).output.empty());
    for (Args a : {Args{"events", "--since", "abc"}, Args{"events", "--since", "-1"},
                   Args{"events", "--since", "99999999999999999999999"}, Args{"events", "--since"},
                   Args{"events", "--since="}, Args{"events", "--bogus"}, Args{"events", "extra"},
                   Args{"events", "--since", "1", "--since", "2"},
                   Args{"events", "--station", "a", "--station", "b"}}) {
        r = run(c, a);
        CHECK(r.exit_code == 2 && has(r.output, "usage:"));
    }
    CHECK(run(c, {"events", "--since", "18446744073709551615"}).exit_code == 0);
    CHECK(run(c, {"events", "--since", "18446744073709551616"}).exit_code == 2);
    CHECK(slurp(c.event_log) == before);  // read-only
}

static void testTornTail() {
    CliContext c;
    c.event_log = makeLog("torn.log");
    { std::ofstream(c.event_log, std::ios::app | std::ios::binary) << "6\t600\tst1\tx\tpartial"; }
    std::string before = slurp(c.event_log);
    auto r = run(c, {"events"});
    CHECK(r.exit_code == 0 && lines(r.output) == 5 && !has(r.output, "partial"));
    CHECK(slurp(c.event_log) == before);
}

static void testMissingLog() {
    CliContext c;
    c.event_log = tmp("missing.log");
    CHECK(run(c, {"events"}).exit_code == 1);
    c.event_log.clear();
    CHECK(run(c, {"events"}).exit_code == 1);
}

static void testDispatch() {
    CliContext c;
    auto r = run(c, {"bogus"});
    CHECK(r.exit_code == 2 && has(r.output, "unknown subcommand: bogus") && has(r.output, usageText()));
    r = run(c, {});
    CHECK(r.exit_code == 0 && r.output == usageText());
    CHECK(run(c, {"--help"}).exit_code == 0 && run(c, {"help"}).exit_code == 0);
}

static void testStatus() {
    CliContext c;
    CHECK(run(c, {"status"}).output == "no stations\n");
    StationSnapshot a, b;
    a.station = "st2"; a.pressure_kpa = 321; a.alarm_mask = 0x5;
    b.station = "st1"; b.flow_lpm = 77;
    c.snapshot = {a, b};
    auto r = run(c, {"status"});
    CHECK(r.exit_code == 0 && lines(r.output) == 2);
    CHECK(r.output.rfind("st1", 0) == 0);
    CHECK(has(r.output, "pressure_kpa=321") && has(r.output, "alarms=0x0005 ALARM") &&
          has(r.output, "flow_lpm=77") && has(r.output, "alarms=0x0000 ok"));
    CHECK(run(c, {"status", "x"}).exit_code == 2);

    CliContext f;
    f.snapshot_file = tmp("snap.txt");
    { std::ofstream(f.snapshot_file) << "# c\nstation=s9 timestamp_s=10 level_mm=500 alarm_mask=1f\n\n"
                                       "station=s1 pressure_kpa=5\nstation=s9 level_mm=600\n"; }
    r = run(f, {"status"});
    CHECK(r.exit_code == 0 && lines(r.output) == 2 && has(r.output, "level_mm=600") &&
          !has(r.output, "level_mm=500"));
    { std::ofstream(f.snapshot_file) << "station=s1\nstation=s2 flow_lpm=abc\n"; }
    r = run(f, {"status"});
    CHECK(r.exit_code == 1 && has(r.output, "line 2"));
    { std::ofstream(f.snapshot_file) << "flow_lpm=1\n"; }
    CHECK(run(f, {"status"}).exit_code == 1);
    f.snapshot_file = tmp("nosnap.txt");
    CHECK(run(f, {"status"}).exit_code == 1);
}

static void testRules() {
    auto lp = tmp("rl.log");
    auto log = EventLog::open(lp);
    std::istringstream in("rule=hp\nkind=pressure_above\nthreshold=5\nrule=lo\nkind=level_below\nenabled=false\n");
    RulesEngine eng(log, RulesEngine::loadRules(in));
    CliContext c;
    c.rules = &eng;
    auto r = run(c, {"rules", "list"});
    CHECK(r.exit_code == 0 && has(r.output, "hp\tpressure_above\tenabled") &&
          has(r.output, "lo\tlevel_below\tdisabled"));
    CHECK(run(c, {"rules", "disable", "hp"}).exit_code == 0 && !eng.isEnabled("hp"));
    CHECK(has(run(c, {"rules", "list"}).output, "hp\tpressure_above\tdisabled"));
    CHECK(run(c, {"rules", "enable", "hp"}).exit_code == 0 && eng.isEnabled("hp"));
    r = run(c, {"rules", "enable", "zzz"});
    CHECK(r.exit_code == 1 && has(r.output, "unknown rule: zzz"));
    CHECK(run(c, {"rules", "enable"}).exit_code == 2);
    CHECK(run(c, {"rules", "enable", "a", "b"}).exit_code == 2);
    CHECK(run(c, {"rules", "list", "x"}).exit_code == 2);
    CHECK(run(c, {"rules", "frob"}).exit_code == 2);
    CHECK(run(c, {"rules"}).exit_code == 2);
    CliContext none;
    CHECK(run(none, {"rules", "list"}).output.empty());
    CHECK(run(none, {"rules", "enable", "hp"}).exit_code == 1);
}

int main() {
    testEvents();
    testTornTail();
    testMissingLog();
    testDispatch();
    testStatus();
    testRules();
    if (failures) std::cerr << failures << " failure(s)\n";
    return failures ? 1 : 0;
}
