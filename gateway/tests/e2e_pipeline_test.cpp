// End-to-end: simulator -> FrameCollector -> RulesEngine -> EventLog, checked
// through the event log and the pumpctl `events` handler. The HTTP /events views
// are checked in e2e_http_test.cpp: pumpctl.hpp and http_status.hpp both declare
// pump::StationSnapshot, so they are kept out of one executable.
// Deterministic (fixed seed, no wall clock); the log lives in a unique
// temporary directory.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "demo_pipeline.hpp"
#include "pumpctl.hpp"

namespace fs = std::filesystem;
using namespace pump;

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #cond "\n"; \
            ++failures;                                                                \
        }                                                                              \
    } while (0)

static std::size_t countType(const std::vector<EventRecord>& v, const std::string& station,
                             const std::string& type) {
    std::size_t n = 0;
    for (const auto& r : v)
        if (r.station_id == station && r.type == type) ++n;
    return n;
}

static std::string cliLine(const EventRecord& r) {
    return std::to_string(r.sequence) + "\t" + std::to_string(r.timestamp_ms) + "\t" +
           r.station_id + "\t" + r.type + "\t" + r.message + "\n";
}

int main() {
    char tmpl[] = "/tmp/e2e_pipelineXXXXXX";
    char* dir = mkdtemp(tmpl);
    if (!dir) { std::cerr << "mkdtemp failed\n"; return 1; }
    const fs::path path = fs::path(dir) / "events.log";

    int appended = 0;
    {
        auto log = EventLog::open(path);
        appended = runDemoPipeline(log);
    }

    // --- Event log -------------------------------------------------------
    const auto rr = EventLog::read(path);
    const auto& ev = rr.records;
    CHECK(rr.clean_end);
    CHECK(static_cast<std::size_t>(appended) == ev.size());
    for (std::size_t i = 0; i < ev.size(); ++i) CHECK(ev[i].sequence == i + 1);

    CHECK(countType(ev, "3", "forecast_overflow") == 1);
    CHECK(countType(ev, "4", "comms_lost") == 1);
    CHECK(countType(ev, "2", "pressure_above") == 1);
    CHECK(ev.size() == 3);  // nothing else, in particular nothing for station 1
    for (const auto& r : ev) {
        CHECK(r.station_id != "1");
        if (r.type == "comms_lost") CHECK(r.station_id == "4");
        if (r.type == "forecast_overflow") {
            CHECK(r.station_id == "3");
            CHECK(r.message.find("predicted high level limit in") != std::string::npos);
            CHECK(r.message.find("(step ") != std::string::npos);
        }
    }

    // --- pumpctl events ----------------------------------------------------
    CliContext ctx;
    ctx.event_log = path;
    {
        auto r = runPumpctl({"events"}, ctx);
        CHECK(r.exit_code == 0);
        std::string expect;
        for (const auto& e : ev) expect += cliLine(e);
        CHECK(r.output == expect);
    }
    {
        auto r = runPumpctl({"events", "--since", "1"}, ctx);
        CHECK(r.exit_code == 0);
        std::string expect;
        for (const auto& e : ev)
            if (e.sequence > 1) expect += cliLine(e);
        CHECK(r.output == expect);
        CHECK(r.output.find("forecast_overflow") == std::string::npos);
    }
    {
        auto r = runPumpctl({"events", "--station", "3"}, ctx);
        CHECK(r.exit_code == 0);
        CHECK(r.output.find("forecast_overflow") != std::string::npos);
        CHECK(r.output.find("comms_lost") == std::string::npos);
        CHECK(r.output.find("pressure_above") == std::string::npos);
    }
    {
        auto r = runPumpctl({"events", "--station", "1"}, ctx);
        CHECK(r.exit_code == 0 && r.output.empty());
    }
    {
        auto r = runPumpctl({"events", "--since", std::to_string(ev.size())}, ctx);
        CHECK(r.exit_code == 0 && r.output.empty());
    }

    fs::remove_all(dir);
    if (failures) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    return 0;
}
