# Runbook

## Toolchain requirements

- CMake 3.25 or newer (also needed for `CMakePresets.json`, version 6).
- A C11 and C++20 compiler: gcc or clang. The strict warning flags and the
  sanitizers are only applied for GNU/Clang compilers.
- A Fortran compiler with Fortran 2008 support. **gfortran is required**: the
  project is declared with `LANGUAGES C CXX Fortran`, so configuration fails
  without one (Debian/Ubuntu: `apt install gfortran`).
- POSIX sockets and pthreads (the HTTP status server and its tests).
- For sanitized builds, the runtimes `libasan` and `libubsan` (and `libtsan` for
  `thread`) matching the compiler.
- No third-party libraries. Everything is built and tested with CMake and CTest.

## Build and test

From a clean build directory:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## CMake options

| Option | Default | Values | Effect |
| --- | --- | --- | --- |
| `PUMP_WERROR` | `ON` | `ON`, `OFF` | Strict warnings, treated as errors, on every target. C/C++ (gcc, clang): `-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror`. Fortran (gfortran): `-Wall -Wextra -pedantic -std=f2008 -Werror`. |
| `PUMP_SANITIZE` | `none` | `none`, `address`, `undefined`, `address+undefined`, `thread` | Sanitizers for C and C++ targets (plus `-fno-omit-frame-pointer`, and `-fno-sanitize-recover=undefined` so undefined behaviour aborts the test). Other values fail configuration. `thread` cannot be combined with `address`. Fortran compiles get no sanitizer flags. |

Example: `cmake -S . -B build -DPUMP_WERROR=OFF -DPUMP_SANITIZE=address+undefined`.

Every target must call `pump_target_warnings(<target>)` (it also applies the
sanitizer policy); the `pump_warnings_coverage` test fails otherwise.

### Presets

`CMakePresets.json` defines configure, build and test presets (Debug, binary
directory `build/<preset>`):

- `dev`: default warning policy, no sanitizers.
- `werror`: `PUMP_WERROR=ON`, no sanitizers.
- `asan-ubsan`: `PUMP_WERROR=ON`, `PUMP_SANITIZE=address+undefined`; the test
  preset sets `ASAN_OPTIONS=detect_leaks=1:strict_string_checks=1`. Leak
  detection needs ptrace; in containers without it run with
  `ASAN_OPTIONS=detect_leaks=0`.

```sh
cmake --preset asan-ubsan
cmake --build --preset asan-ubsan
ctest --preset asan-ubsan
```

## Running the demo

`pump_demo` runs a scripted scenario with four stations (1 normal, 2 high
pressure, 3 rising level, 4 silent) through the whole pipeline and prints the
resulting events. The log file must not exist yet.

```sh
build/gateway/pump_demo --log /tmp/pump-demo.log
```

Expected output (tab separated: sequence, timestamp in ms, station, type, message):

```
3 events written to /tmp/pump-demo.log
1	3000	3	forecast_overflow	tank_overflow_forecast: predicted high level limit in 4.0 s (step 4)
2	5000	4	comms_lost	station_silent: no frames for 4000 ms
3	6000	2	pressure_above	high_pressure: pressure 739.000000 kPa above 650.000000
```

Other executables (in `build/gateway/`):

- `pumpctl [--log PATH] [--snapshot PATH] [--rules PATH] <command>`: `status`,
  `events [--since N] [--station ID]`, `rules list|enable|disable <name>`.
  Example: `build/gateway/pumpctl --log /tmp/pump-demo.log events --since 1`.
- `sim_station_cli [--list] [--scenario <name>] [--seed <n>] [--stations <1..20>]
  [--ticks <n>] [--hex]`: raw simulator bytes. Scenarios: `normal`,
  `high_pressure`, `falling_level`, `silent`, `rising_level`.

The HTTP status interface is a library (`pump::HttpServer`, GET only, default
bind `127.0.0.1`) with routes `/health`, `/stations` and `/events?since=N`. It
is exercised by `gateway_http_loopback_test` and `e2e_pipeline_http_loopback`.

## Tests

`ctest --test-dir build -N` lists them. The end-to-end tests are
`e2e_pipeline` (log and `pumpctl events`), `e2e_pipeline_http_handler` and
`e2e_pipeline_http_loopback`; the last exits 77 (reported as skipped) only when
sockets are unavailable. They use a fixed seed, no clock, ephemeral ports and
unique temporary directories, so `ctest -j` is safe.

## Architecture

```
StationSimulator (C++, uses the C frame codec)
      | bytes (Modbus-RTU-style frames)
      v
FrameCollector --(pump_device C ABI, C11)--> samples, alarm edges
      v
RulesEngine --(HydroModel --> Fortran hydro)--> EventLog (append-only file)
                                                   |
                                  +----------------+----------------+
                                  v                                 v
                           pumpctl events                  HTTP GET /events
```

- **C11, `device/`**: `crc16` (CRC-16/Modbus), the frame codec
  (`frame_encode`/`frame_decode`), telemetry, alarm limits with hysteresis and
  persistence, and the `pump_device` C ABI (`pump_device.h`, target
  `pumpstation::device`). It never allocates.
- **C++20, `gateway/`**: `FrameCollector` (wraps the C ABI; C types do not leak
  into public headers), `RulesEngine` (`pressure_above`, `level_below`,
  `comms_lost`, `alarm_edge`, `forecast_overflow`), `EventLog`, `pumpctl`,
  `HttpServer`/`http_status`, `StationSimulator`, `HydroModel` and the demo
  pipeline.
- **Fortran 2008, `hydro/`**: `pump_curves` and `reservoir` modules exposed
  through `ISO_C_BINDING` and the C header `hydro.h`; `HydroModel` wraps them
  for C++ (used by the `forecast_overflow` rule).
