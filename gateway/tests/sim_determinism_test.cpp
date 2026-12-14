#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <vector>

#include "station_simulator.hpp"

using namespace pump;

static int failures;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static std::vector<std::byte> readAll(StationSimulator& s, std::size_t chunk) {
    std::vector<std::byte> out, buf(chunk);
    while (std::size_t n = s.read(buf)) out.insert(out.end(), buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(n));
    return out;
}

int main() {
    for (auto name : scenarioNames()) {
        for (std::size_t n : {1u, 5u, 20u}) {
            SimConfig c;
            c.seed = 42;
            c.stations = n;
            c.ticks = 12;
            c.default_scenario = *scenarioFromName(name);
            StationSimulator a(c), b(c);
            CHECK(!a.bytes().empty());
            CHECK(a.bytes() == b.bytes());
            auto first = readAll(a, 4096);
            CHECK(first == a.bytes());
            a.reset();
            CHECK(readAll(a, 4096) == first);
            for (std::size_t chunk : {1u, 7u, 64u}) {
                a.reset();
                CHECK(readAll(a, chunk) == first);
            }
        }
    }
    SimConfig c1, c2;
    c1.seed = 1; c2.seed = 2;
    c1.stations = c2.stations = 3;
    CHECK(StationSimulator(c1).bytes() != StationSimulator(c2).bytes());

    CHECK(scenarioNames().size() == 5);
    for (auto n : scenarioNames()) {
        auto s = scenarioFromName(n);
        CHECK(s && scenarioName(*s) == n);
    }
    CHECK(!scenarioFromName("bogus"));

    for (std::size_t bad : {0u, 21u}) {
        SimConfig c; c.stations = bad;
        bool thrown = false;
        try { StationSimulator s(c); } catch (const std::invalid_argument&) { thrown = true; }
        CHECK(thrown);
    }
    return failures ? 1 : 0;
}
