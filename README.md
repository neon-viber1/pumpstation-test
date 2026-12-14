# pumpstation-test
ZOrg e2e test: pump station telemetry (C11 + C++20 + Fortran 2008)

## Build and test

Requirements: CMake 3.25 or newer and a C11/C++20 compiler (gcc or clang) and a Fortran compiler (e.g. gfortran).

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Build options

- `PUMP_WERROR` (default `ON`): applies strict warnings and treats warnings as errors on every target. Disable with `-DPUMP_WERROR=OFF`, for example when a newer compiler adds warnings. Flags are applied only for GNU/Clang compilers (gfortran for Fortran):
  - C and C++ (gcc, clang): `-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror`
  - Fortran (gfortran): `-Wall -Wextra -pedantic -std=f2008 -Werror`

The flags are applied through the single helper `pump_target_warnings(<target>)` in `cmake/PumpWarnings.cmake`. Every new library, executable and test target must call it; the `pump_warnings_coverage` CTest test fails if a target does not.

Layout:

- `device/` – device side (C11); `pump_crc16.h` provides `crc16_modbus` (CRC-16/Modbus); `pump_frame.h` provides `frame_encode`/`frame_decode`; `pump_device.h` is the public C ABI (static library `pump_device`, CMake target `pumpstation::device`)
- `gateway/` – station gateway (C++20)
- `hydro/` – hydraulic model (Fortran 2008, ISO_C_BINDING, C header `hydro.h`)
- `tests/` – cross-module tests
- `docs/` – documentation
