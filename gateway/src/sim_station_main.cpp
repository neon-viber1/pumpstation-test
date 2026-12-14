#include <charconv>
#include <cstdio>
#include <cstring>
#include <exception>
#include <string>
#include <string_view>

#include "station_simulator.hpp"

namespace {

int usage(const char* msg) {
    std::fprintf(stderr, "sim_station_cli: %s\n", msg);
    std::fprintf(stderr,
                 "usage: sim_station_cli [--list] [--scenario <name>] [--seed <n>] "
                 "[--stations <1..20>] [--ticks <n>] [--hex]\n");
    return 2;
}

template <class T>
bool parse(const char* s, T& out) {
    std::string_view v(s);
    auto r = std::from_chars(v.data(), v.data() + v.size(), out);
    return r.ec == std::errc() && r.ptr == v.data() + v.size();
}

}  // namespace

int main(int argc, char** argv) {
    pump::SimConfig cfg;
    bool hex = false;
    for (int i = 1; i < argc; ++i) {
        std::string_view a = argv[i];
        if (a == "--list") {
            for (auto n : pump::scenarioNames()) std::printf("%.*s\n", static_cast<int>(n.size()), n.data());
            return 0;
        }
        if (a == "--hex") { hex = true; continue; }
        if (a != "--scenario" && a != "--seed" && a != "--stations" && a != "--ticks")
            return usage("unknown argument");
        if (i + 1 >= argc) return usage("missing value");
        const char* v = argv[++i];
        if (a == "--scenario") {
            auto sc = pump::scenarioFromName(v);
            if (!sc) return usage("unknown scenario");
            cfg.default_scenario = *sc;
        } else if (a == "--seed") {
            if (!parse(v, cfg.seed)) return usage("bad seed");
        } else if (a == "--stations") {
            if (!parse(v, cfg.stations) || cfg.stations < 1 || cfg.stations > pump::kSimMaxStations)
                return usage("stations must be in 1..20");
        } else {
            if (!parse(v, cfg.ticks)) return usage("bad ticks");
        }
    }
    try {
        pump::StationSimulator sim(cfg);
        const auto& b = sim.bytes();
        if (hex) {
            for (auto x : b) std::printf("%02x", static_cast<unsigned>(x));
            std::printf("\n");
        } else if (!b.empty()) {
            std::fwrite(b.data(), 1, b.size(), stdout);
        }
    } catch (const std::exception& e) {
        return usage(e.what());
    }
    return 0;
}
