#include "hydro.h"

#include <math.h>
#include <stdio.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s\n", #c); failures++; } } while (0)

int main(void)
{
    double q = 0.0;
    const double expected = (-1.0 + sqrt(161.0)) / 4.0;

    CHECK(fabs(hydro_pump_head(2.0, 50.0, 2.0, 1.0) - 42.0) < 1e-12);
    CHECK(fabs(hydro_system_head(2.0, 10.0, 3.0) - 22.0) < 1e-12);
    CHECK(fabs(hydro_pump_efficiency(4.0, 4.0, 0.8) - 0.8) < 1e-12);
    CHECK(hydro_pump_efficiency(8.0, 4.0, 0.8) == 0.0);

    CHECK(hydro_operating_point(50.0, 2.0, 1.0, 10.0, 3.0, 10.0, 1e-12, &q) == 0);
    CHECK(fabs(q - expected) < 1e-6);
    CHECK(fabs(hydro_pump_head(q, 50.0, 2.0, 1.0) - hydro_system_head(q, 10.0, 3.0)) < 1e-6);

    /* root near q_max */
    CHECK(hydro_operating_point(50.0, 2.0, 1.0, 10.0, 3.0, 2.9222, 1e-12, &q) == 0);

    /* negative cases */
    CHECK(hydro_operating_point(50.0, 2.0, 1.0, 100.0, 3.0, 10.0, 1e-12, &q) != 0);
    CHECK(hydro_operating_point(50.0, 2.0, 1.0, 10.0, 3.0, 10.0, 0.0, &q) != 0);
    CHECK(hydro_operating_point(50.0, 2.0, 1.0, 10.0, 3.0, 0.0, 1e-12, &q) != 0);
    CHECK(hydro_operating_point(50.0, 2.0, 1.0, 10.0, 3.0, 1.0, 1e-12, &q) != 0);

    return failures ? 1 : 0;
}
