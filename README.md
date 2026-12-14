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

- `PUMP_SANITIZE` (default `none`): one of `none`, `address`, `undefined`, `address+undefined`, `thread`. Any other value fails configuration with a message listing the allowed values. The sanitizer flags (plus `-fno-omit-frame-pointer`, and `-fno-sanitize-recover=undefined` so undefined behaviour aborts the test) are applied to C and C++ compiles and to links driven by the C or C++ compiler, and only with gcc or clang; other compilers get a warning and no flags. Fortran compiles and gfortran-driven links get none, so the Fortran library links into sanitized executables unchanged. The sanitizer runtimes (libasan, libubsan, libtsan) must be installed. `thread` cannot be combined with `address`; it is configurable but is not part of the required presets.

The flags are applied through `pump_target_sanitize(<target>)` in `cmake/PumpSanitize.cmake`, which `pump_target_warnings()` calls, so one call per target covers both policies. The `pump_warnings_coverage` test also fails if a target did not go through the sanitizer helper.

## Presets

`CMakePresets.json` (CMake 3.25 or newer) defines configure, build and test presets with the same names. All use `CMAKE_BUILD_TYPE=Debug` and build in `build/<preset>`:

- `dev`: default warning policy, no sanitizers.
- `werror`: `PUMP_WERROR=ON`, no sanitizers.
- `asan-ubsan`: `PUMP_WERROR=ON`, `PUMP_SANITIZE=address+undefined`; the test preset sets `ASAN_OPTIONS=detect_leaks=1:strict_string_checks=1` and `UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1`.

```sh
cmake --preset asan-ubsan
cmake --build --preset asan-ubsan
ctest --preset asan-ubsan
```

The full suite passes under `address+undefined` with gcc and with clang; the sanitizers found no defects in the existing code, so no source fixes or regression tests were needed. Leak detection (LeakSanitizer) needs ptrace support and may not work in some containers.

See [docs/runbook.md](docs/runbook.md) for the full runbook (toolchain, options, demo, architecture).

Layout:

- `device/` – device side (C11); `pump_crc16.h` provides `crc16_modbus` (CRC-16/Modbus); `pump_frame.h` provides `frame_encode`/`frame_decode`; `pump_device.h` is the public C ABI (static library `pump_device`, CMake target `pumpstation::device`)
- `gateway/` – station gateway (C++20)
- `hydro/` – hydraulic model (Fortran 2008, ISO_C_BINDING, C header `hydro.h`)
- `tests/` – cross-module tests
- `docs/` – documentation
