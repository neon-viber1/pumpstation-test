#ifndef HYDRO_H
#define HYDRO_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Pump head: H = h0 - a*q - b*q^2 */
double hydro_pump_head(double q, double h0, double a, double b);

/* Efficiency: eta_max * (1 - ((q - q_bep)/q_bep)^2), clamped to >= 0.
   Returns 0 when q_bep <= 0. */
double hydro_pump_efficiency(double q, double q_bep, double eta_max);

/* Static system curve: H = h_static + k*q^2 */
double hydro_system_head(double q, double h_static, double k);

/* Operating point by bisection on pump head minus system head over
   [0, q_max]. Writes the flow to *q_op.
   Returns 0 on success, 1 for invalid arguments (q_max <= 0 or tol <= 0),
   2 when the curves do not cross in [0, q_max]. */
int hydro_operating_point(double h0, double a, double b,
                          double h_static, double k,
                          double q_max, double tol, double *q_op);

/* Reservoir level forecast by explicit Euler mass balance.
   Units: level0, height, out in m; area in m2; inflow, outflow in m3/s;
   dt in s. inflow, outflow and out each have n elements; out[i] is the
   level after step i. The level is clamped to [0, height] at every step
   (level0 is clamped too). Returns 0 on success, 1 for invalid arguments
   (area <= 0, height < 0, dt < 0), in which case out is not written. */
int hydro_forecast_levels(const double *inflow, const double *outflow,
                          size_t n, double level0, double area,
                          double height, double dt, double *out);

#ifdef __cplusplus
}
#endif

#endif /* HYDRO_H */
