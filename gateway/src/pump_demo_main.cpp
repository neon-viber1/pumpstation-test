// Runs the scripted four-station scenario and prints the resulting events.
#include <cstdio>
#include <exception>
#include <filesystem>
#include <string>

#include "demo_pipeline.hpp"
#include "pumpctl.hpp"

int main(int argc, char** argv) {
    if (argc != 3 || std::string(argv[1]) != "--log") {
        std::fprintf(stderr, "usage: pump_demo --log <new event log file>\n");
        return 2;
    }
    const std::filesystem::path path = argv[2];
    try {
        if (std::filesystem::exists(path)) {
            std::fprintf(stderr, "pump_demo: %s already exists\n", path.string().c_str());
            return 2;
        }
        int n = 0;
        {
            auto log = pump::EventLog::open(path);
            n = pump::runDemoPipeline(log);
        }
        std::printf("%d events written to %s\n", n, path.string().c_str());
        pump::CliContext ctx;
        ctx.event_log = path;
        auto r = pump::cmdEvents({}, ctx);
        std::fputs(r.output.c_str(), stdout);
        return r.exit_code;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "pump_demo: %s\n", e.what());
        return 1;
    }
}
