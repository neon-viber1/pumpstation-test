# pumpstation-test
ZOrg e2e test: pump station telemetry (C11 + C++20 + Fortran 2008)

## Build and test

Requirements: CMake 3.25 or newer and a C11/C++20 compiler (gcc or clang) and a Fortran compiler (e.g. gfortran).

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Layout:

- `device/` – device side (C11); `pump_crc16.h` provides `crc16_modbus` (CRC-16/Modbus); `pump_frame.h` provides `frame_encode`/`frame_decode`; `pump_device.h` is the public C ABI (static library `pump_device`, CMake target `pumpstation::device`)
- `gateway/` – station gateway (C++20)
- `hydro/` – hydraulic model (Fortran 2008, ISO_C_BINDING, C header `hydro.h`)
- `tests/` – cross-module tests
- `docs/` – documentation
