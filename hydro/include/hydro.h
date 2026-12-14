#ifndef HYDRO_H
#define HYDRO_H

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

#ifdef __cplusplus
}
#endif

#endif /* HYDRO_H */
