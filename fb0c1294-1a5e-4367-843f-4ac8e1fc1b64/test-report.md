All runs used `env -u CLAUDECODE -u AI_AGENT`, gcc 12.
- Base revision: 32 tests listed, none end-to-end. `sim_station_cli --list` printed normal, high_pressure, falling_level, silent. `--scenario rising_level` exited 2 with "unknown scenario".
- Clean build: `rm -rf build && cmake -S . -B build && cmake --build build && ctest`. 35/35 passed with no warnings under -Werror.
- `ctest -R e2e -j4` run 3 times: 3/3 each time. Full `ctest -j4`: 35/35.
- `cmake --preset asan-ubsan`, build, `ctest --preset asan-ubsan`: 35/35 passed. LeakSanitizer worked, so no `detect_leaks=0` rerun was needed.
- Negative checks: replacing the forecast rule with an unreachable pressure rule made all three e2e tests fail. Disabling comms_lost did the same. After reverting, all passed.
- Demo: `pump_demo --log` output matches the runbook. `pumpctl --log ... events --since 1` printed events 2 and 3. `sim_station_cli --list` now ends with rising_level.
- Socket failure: with an `LD_PRELOAD` shim making `socket()` fail, the loopback test exits 77 ("skipping: socket: Permission denied") and ctest reports Skipped. Without the shim it passes.

1. Check whether the base revision already provides all pieces: configure and build in a fresh directory, run `ctest --test-dir build -N`, and confirm there is no existing end-to-end test and that sim_station_cli --list prints normal, high_pressure, falling_level, silent (and what a rising-level run currently yields).
passed: Fresh base build in /tmp/base-build: `ctest -N` listed 32 tests, none end-to-end. `sim_station_cli --list` printed normal, high_pressure, falling_level, silent. `--scenario rising_level` printed 'unknown scenario' and exited 2.

2. Fresh configure/build/test: `rm -rf build && cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure`; all tests pass including e2e_pipeline.
passed: `rm -rf build && cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure`: 100% passed, 35/35, including e2e_pipeline, e2e_pipeline_http_handler, e2e_pipeline_http_loopback and pump_warnings_coverage.

3. Run `ctest --test-dir build -R e2e --output-on-failure -j4` repeatedly (e.g. 3 times, also in parallel with -j) to confirm determinism and no port/temp-file collisions.
passed: `ctest -R e2e -j4` ran 3 times and passed 3/3 each time. Full `ctest -j4` passed 35/35.

4. Run the sanitizer preset: `cmake --preset asan-ubsan && cmake --build --preset asan-ubsan && ctest --preset asan-ubsan` (leak detection may be unavailable in the sandbox; if LeakSanitizer fails because of ptrace, rerun with ASAN_OPTIONS=detect_leaks=0 and note it).
passed: `cmake --preset asan-ubsan`, `cmake --build --preset asan-ubsan`, `ctest --preset asan-ubsan`: 35/35 passed. LeakSanitizer worked, so no `detect_leaks=0` rerun was needed.

5. Negative check: temporarily disable the forecast_overflow rule or the comms_lost rule in the test config (or make the silent station send frames) and confirm the e2e test fails, then revert.
passed: Replacing the forecast_overflow rule with an unreachable pressure rule made e2e_pipeline, e2e_pipeline_http_handler and e2e_pipeline_http_loopback fail. Disabling comms_lost failed all three as well. After reverting from a backup, all 3 passed and `git diff` was empty for the file.

6. Run the demo executable (or sim_station_cli | scenario) and `pumpctl --log <tmp> events` manually from the build tree to confirm the runbook commands work as written; check every command and option in docs/runbook.md against CMake files via grep.
passed: Ran `build/gateway/pump_demo --log /tmp/d1.log`: it printed the 3 events shown in the runbook. `pumpctl --log /tmp/d1.log events --since 1` printed events 2 and 3. `sim_station_cli --list` printed rising_level last. The options in the runbook match the grep of CMake files: only PUMP_WERROR (option) and PUMP_SANITIZE (cache string) exist.

7. Native-equivalent for HTTP: run the loopback part and confirm it exits 77 only when socket creation fails.
passed: Without sockets blocked, `e2e_http_test loopback` exits 0. With an LD_PRELOAD shim making `socket()` fail, it prints 'skipping: socket: Permission denied' and exits 77, and ctest reports Skipped. The in-process e2e_pipeline_http_handler test never skips.

Frontend verification: not_applicable
Backend C/C++/Fortran, CMake and docs change with no rendered UI.