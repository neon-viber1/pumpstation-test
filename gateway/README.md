# gateway/

Station gateway (C++20).

## HydroModel

`pump::HydroModel` (`include/hydro_model.hpp`) wraps the Fortran hydraulic
model through `hydro/include/hydro.h`: `operatingPoint`, `pumpHead`,
`systemHead`, `pumpEfficiency` and `forecastLevels` (with `std::span`
arguments, plus an overload returning `std::vector<double>`).

- Mismatched `inflow`/`outflow`/`out` sizes, non-finite values and arguments
  outside the Fortran contract throw `std::invalid_argument` before Fortran is
  called.
- An operating point that does not exist in `[0, q_max]` throws
  `std::runtime_error`.
- Empty forecast spans return without calling Fortran.

The `pump_gateway` library links `pumpstation::hydro`.
