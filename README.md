# pumpstation-test
ZOrg e2e test: pump station telemetry (C11 + C++20 + Fortran 2008)

## Build and test

Requirements: CMake 3.25 or newer and a C11/C++20 compiler (gcc or clang).

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Layout:

- `device/` – device side (C11); `pump_crc16.h` provides `crc16_modbus` (CRC-16/Modbus)
- `gateway/` – station gateway (C++20)
- `hydro/` – reserved for the Fortran 2008 model
- `tests/` – cross-module tests
- `docs/` – documentation
