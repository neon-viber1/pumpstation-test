#include "hydro.h"

#include <math.h>
#include <stdio.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (line %d)\n", #c, __LINE__); failures++; } } while (0)

static int all_near(const double *v, size_t n, double x)
{
    for (size_t i = 0; i < n; i++)
        if (fabs(v[i] - x) > 1e-9) return 0;
    return 1;
}

int main(void)
{
    double in[5], outf[5], out[5];
    size_t i;

    /* constant inflow: linear rise */
    for (i = 0; i < 5; i++) { in[i] = 0.5; outf[i] = 0.0; }
    CHECK(hydro_forecast_levels(in, outf, 5, 1.0, 10.0, 100.0, 10.0, out) == 0);
    for (i = 0; i < 5; i++) CHECK(fabs(out[i] - (1.5 + 0.5 * (double)i)) < 1e-9);

    /* balanced flow stays level */
    for (i = 0; i < 5; i++) { in[i] = 0.4; outf[i] = 0.4; }
    CHECK(hydro_forecast_levels(in, outf, 5, 2.0, 10.0, 100.0, 10.0, out) == 0);
    CHECK(all_near(out, 5, 2.0));

    /* empty tank clamps at zero */
    for (i = 0; i < 5; i++) { in[i] = 0.0; outf[i] = 1.0; }
    CHECK(hydro_forecast_levels(in, outf, 4, 0.5, 10.0, 100.0, 10.0, out) == 0);
    CHECK(all_near(out, 4, 0.0));

    /* recovery after empty: rises from zero */
    in[0] = 0.0; outf[0] = 1.0; in[1] = 1.0; outf[1] = 0.0;
    CHECK(hydro_forecast_levels(in, outf, 2, 0.5, 10.0, 100.0, 10.0, out) == 0);
    CHECK(fabs(out[0]) < 1e-9 && fabs(out[1] - 1.0) < 1e-9);

    /* overflow clamps at tank height */
    for (i = 0; i < 5; i++) { in[i] = 1.0; outf[i] = 0.0; }
    CHECK(hydro_forecast_levels(in, outf, 4, 4.0, 10.0, 5.0, 10.0, out) == 0);
    CHECK(all_near(out, 4, 5.0));

    /* initial level above height is clamped */
    CHECK(hydro_forecast_levels(in, outf, 2, 9.0, 10.0, 5.0, 0.0, out) == 0);
    CHECK(all_near(out, 2, 5.0));

    /* n == 0 leaves out untouched */
    out[0] = 42.0;
    CHECK(hydro_forecast_levels(in, outf, 0, 1.0, 10.0, 5.0, 10.0, out) == 0);
    CHECK(out[0] == 42.0);

    /* invalid arguments: nonzero, out untouched */
    out[0] = 42.0;
    CHECK(hydro_forecast_levels(in, outf, 1, 1.0, 0.0, 5.0, 10.0, out) != 0);
    CHECK(hydro_forecast_levels(in, outf, 1, 1.0, 10.0, -1.0, 10.0, out) != 0);
    CHECK(hydro_forecast_levels(in, outf, 1, 1.0, 10.0, 5.0, -1.0, out) != 0);
    CHECK(out[0] == 42.0);

    return failures ? 1 : 0;
}
