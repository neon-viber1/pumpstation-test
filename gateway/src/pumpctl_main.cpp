#include <unistd.h>

#include <cstdio>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>

#include "pumpctl.hpp"

using namespace pump;

int main(int argc, char** argv) {
    Args all(argv + 1, argv + argc);
    CliContext ctx;
    std::filesystem::path rulesPath;
    std::size_t i = 0;
    for (; i < all.size(); ++i) {
        const std::string& a = all[i];
        std::filesystem::path* target = a == "--log" ? &ctx.event_log
                                        : a == "--snapshot" ? &ctx.snapshot_file
                                        : a == "--rules" ? &rulesPath : nullptr;
        if (!target) break;
        if (i + 1 >= all.size()) {
            std::cerr << "pumpctl: missing value for " << a << "\n" << usageText();
            return 2;
        }
        *target = all[++i];
    }
    Args rest(all.begin() + static_cast<std::ptrdiff_t>(i), all.end());

    // The engine needs an EventLog; use a scratch log so the real one is never
    // opened for writing. Rule toggles live only for this process.
    std::filesystem::path scratch;
    std::unique_ptr<EventLog> scratchLog;
    std::unique_ptr<RulesEngine> engine;
    if (!rulesPath.empty()) {
        try {
            auto rules = RulesEngine::loadRules(rulesPath);
            scratch = std::filesystem::temp_directory_path() /
                      ("pumpctl-scratch-" + std::to_string(::getpid()) + ".log");
            scratchLog = std::make_unique<EventLog>(EventLog::open(scratch));
            engine = std::make_unique<RulesEngine>(*scratchLog, std::move(rules));
            ctx.rules = engine.get();
        } catch (const std::exception& e) {
            std::cerr << "pumpctl: " << e.what() << "\n";
            return 1;
        }
    }
    CliResult r = runPumpctl(rest, ctx);
    (r.exit_code == 0 ? std::cout : std::cerr) << r.output;
    std::cout.flush();
    if (!scratch.empty()) {
        std::error_code ec;
        std::filesystem::remove(scratch, ec);
    }
    return r.exit_code;
}
