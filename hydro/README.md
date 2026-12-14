# hydro/

Fortran 2008 hydraulic model (requires a Fortran compiler such as gfortran).

- `src/pump_curves.f90` – module `pump_curves`: pump head `H = h0 - a*Q - b*Q^2`,
  efficiency curve, static system curve `H = h_static + k*Q^2`, and a bisection
  operating-point solver. Routines are bound with `ISO_C_BINDING`.
- `src/reservoir.f90` – module `reservoir`: `hydro_forecast_levels(inflow, outflow, n,
  level0, area, height, dt, out)`, an explicit-Euler tank level forecast clamped to
  `[0, height]` at every step. Arrays are assumed-size (`(*)`), no descriptors.
- `include/hydro.h` – C/C++ header declaring the bound routines (`hydro_*`).
- `tests/` – Fortran unit tests (`hydro_fortran_test`, `hydro_reservoir_fortran_test`) and C tests
  (`hydro_c_test`, `hydro_reservoir_c_test`).
