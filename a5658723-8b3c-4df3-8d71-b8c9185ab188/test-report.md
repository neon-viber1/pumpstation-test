I ran a clean configure and build with CLAUDECODE and AI_AGENT unset. The full ctest run passed 22 of 22 tests, including pumpctl_test, and `ctest -R pumpctl` passed 1 of 1. The binary smoke runs behaved as expected, and a grep check found no third-party includes and no EventLog write calls from pumpctl code.

1. Configure and build from scratch: cmake -S . -B build && cmake --build build; confirm the pumpctl executable and pumpctl_test are built.
passed: `rm -rf build; cmake -S . -B build && cmake --build build --parallel 1` succeeded. build/gateway/pumpctl and the pumpctl_test target were built.

2. Run ctest --test-dir build --output-on-failure and confirm all existing tests plus pumpctl_test pass.
passed: `ctest --test-dir build --output-on-failure` reported 100% tests passed, 0 failed out of 22.

3. Run ctest --test-dir build -R pumpctl --output-on-failure to run the new tests alone, including the events --since, unknown-subcommand (exit 2 with usage), torn-tail and log-unmodified cases.
passed: `ctest --test-dir build -R pumpctl --output-on-failure` passed 1 of 1 (pumpctl_test).

4. Smoke-run the built binary: ./build/gateway/pumpctl bogus (check whether it exits 2 and prints usage; use the actual output path of the build) and ./build/gateway/pumpctl events --log <temp log created by the tests or a tiny helper> --since 2 to check filtering end to end.
passed: `build/gateway/pumpctl bogus` printed 'pumpctl: unknown subcommand: bogus' followed by the usage text and exited with rc=2. I created a log of 5 events with a small helper. `pumpctl --log l.log events --since 2` printed seq 3, 4 and 5 and exited with rc=0.

5. Confirm by grep that gateway/ sources add no third-party includes and that no EventLog write/modify API is called from pumpctl code other than the reader.
passed: The pumpctl sources include only the standard library, unistd.h, and the repo headers pumpctl.hpp, rules_engine.hpp and event_log.hpp. The only EventLog call in pumpctl.cpp is EventLog::read, at line 209.

Frontend verification: not_applicable
Command-line tool with no rendered UI.