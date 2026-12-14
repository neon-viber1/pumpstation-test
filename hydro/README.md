# hydro/

Fortran 2008 hydraulic model (requires a Fortran compiler such as gfortran).

- `src/pump_curves.f90` – module `pump_curves`: pump head `H = h0 - a*Q - b*Q^2`,
  efficiency curve, static system curve `H = h_static + k*Q^2`, and a bisection
  operating-point solver. Routines are bound with `ISO_C_BINDING`.
- `include/hydro.h` – C/C++ header declaring the bound routines (`hydro_*`).
- `tests/` – Fortran unit test (`hydro_fortran_test`) and C test (`hydro_c_test`).
