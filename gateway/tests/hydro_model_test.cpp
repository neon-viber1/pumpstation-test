#include "hydro_model.hpp"

#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <vector>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL: %s (line %d)\n", #c, __LINE__); failures++; } } while (0)

template <class E, class F>
static bool throws(F&& f)
{
    try { f(); } catch (const E&) { return true; } catch (...) { return false; }
    return false;
}

using pump::HydroModel;

int main()
{
    const HydroModel m;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();

    // Operating point (values from hydro/tests/test_hydro.c)
    const double expected = (-1.0 + std::sqrt(161.0)) / 4.0;
    CHECK(std::fabs(m.operatingPoint(50, 2, 1, 10, 3, 10, 1e-12) - expected) < 1e-6);
    CHECK(std::fabs(m.pumpHead(2, 50, 2, 1) - 42.0) < 1e-12);
    CHECK(std::fabs(m.systemHead(2, 10, 3) - 22.0) < 1e-12);
    CHECK(std::fabs(m.pumpEfficiency(4, 4, 0.8) - 0.8) < 1e-12);
    CHECK(m.pumpEfficiency(8, 4, 0.8) == 0.0);
    CHECK(throws<std::runtime_error>([&] { m.operatingPoint(50, 2, 1, 100, 3, 10, 1e-12); }));
    CHECK(throws<std::runtime_error>([&] { m.operatingPoint(50, 2, 1, 10, 3, 1, 1e-12); }));
    CHECK(throws<std::invalid_argument>([&] { m.operatingPoint(50, 2, 1, 10, 3, 10, 0.0); }));
    CHECK(throws<std::invalid_argument>([&] { m.operatingPoint(50, 2, 1, 10, 3, 0.0, 1e-12); }));
    CHECK(throws<std::invalid_argument>([&] { m.operatingPoint(nan, 2, 1, 10, 3, 10, 1e-12); }));
    CHECK(throws<std::invalid_argument>([&] { m.operatingPoint(50, 2, 1, 10, inf, 10, 1e-12); }));

    // Forecast (values from hydro/tests/test_reservoir.c)
    {
        std::vector<double> in(5, 0.5), of(5, 0.0);
        auto out = m.forecastLevels(in, of, 1.0, 10.0, 100.0, 10.0);
        CHECK(out.size() == 5);
        for (std::size_t i = 0; i < out.size(); i++)
            CHECK(std::fabs(out[i] - (1.5 + 0.5 * double(i))) < 1e-9);
    }
    {
        std::array<double, 5> in{0.4, 0.4, 0.4, 0.4, 0.4}, of = in, out{};
        m.forecastLevels(in, of, 2.0, 10.0, 100.0, 10.0, out);  // std::array -> spans
        for (double v : out) CHECK(std::fabs(v - 2.0) < 1e-9);
    }
    {
        double in[4] = {0, 0, 0, 0}, of[4] = {1, 1, 1, 1}, out[4];  // C arrays
        m.forecastLevels(in, of, 0.5, 10.0, 100.0, 10.0, out);
        for (double v : out) CHECK(std::fabs(v) < 1e-9);
    }
    {
        const std::vector<double> in(4, 1.0), of(4, 0.0);
        auto out = m.forecastLevels(in, of, 4.0, 10.0, 5.0, 10.0);  // const vectors
        for (double v : out) CHECK(std::fabs(v - 5.0) < 1e-9);
        out = m.forecastLevels(in, of, 9.0, 10.0, 5.0, 0.0);  // level0 > height clamped
        for (double v : out) CHECK(std::fabs(v - 5.0) < 1e-9);
    }

    // Mismatched sizes: every pair
    {
        std::vector<double> a(3, 0.0), b(2, 0.0), c(3, 0.0), d(2, 0.0);
        CHECK(throws<std::invalid_argument>([&] { m.forecastLevels(a, b, 1, 10, 5, 1, std::span<double>(c)); }));
        CHECK(throws<std::invalid_argument>([&] { m.forecastLevels(b, a, 1, 10, 5, 1, std::span<double>(c)); }));
        CHECK(throws<std::invalid_argument>([&] { m.forecastLevels(a, a, 1, 10, 5, 1, std::span<double>(d)); }));
        CHECK(throws<std::invalid_argument>([&] { m.forecastLevels(b, b, 1, 10, 5, 1, std::span<double>(c)); }));
    }

    // Invalid scalars; out must stay untouched
    {
        std::vector<double> in(2, 1.0), of(2, 0.0), out(2, 42.0);
        auto call = [&](double l0, double area, double h, double dt) {
            m.forecastLevels(in, of, l0, area, h, dt, std::span<double>(out));
        };
        CHECK(throws<std::invalid_argument>([&] { call(nan, 10, 5, 1); }));
        CHECK(throws<std::invalid_argument>([&] { call(1, inf, 5, 1); }));
        CHECK(throws<std::invalid_argument>([&] { call(1, 0.0, 5, 1); }));
        CHECK(throws<std::invalid_argument>([&] { call(1, -1.0, 5, 1); }));
        CHECK(throws<std::invalid_argument>([&] { call(1, 10, -1.0, 1); }));
        CHECK(throws<std::invalid_argument>([&] { call(1, 10, 5, -1.0); }));
        CHECK(throws<std::invalid_argument>([&] { call(1, 10, 5, nan); }));
        in[1] = nan;
        CHECK(throws<std::invalid_argument>([&] { call(1, 10, 5, 1); }));
        CHECK(out[0] == 42.0 && out[1] == 42.0);
    }

    // Empty spans: no throw, out untouched
    {
        std::vector<double> e;
        m.forecastLevels(e, e, 1.0, 10.0, 5.0, 1.0, std::span<double>(e));
        CHECK(m.forecastLevels(e, e, 1.0, 10.0, 5.0, 1.0).empty());
    }

    return failures ? 1 : 0;
}
