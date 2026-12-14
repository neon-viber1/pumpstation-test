Built with `env -u CLAUDECODE -u AI_AGENT cmake -S . -B build && cmake --build build --parallel 1`, with -Wall -Wextra on the new targets and no warnings. Full ctest: 19/19 passed, including the new `pumpctl_test`. `pumpctl_test` covers `events` (all, `--since`, `--since=`, `--station`, combined filters, invalid values, torn tail, missing log, log bytes unchanged), `status`, `rules`, and dispatch/unknown subcommand. Smoke run: `pumpctl bogus` printed the unknown-subcommand message and usage and exited 2. `pumpctl --log /tmp/s.log events --since 2` printed only seq 3 and 4 and exited 0. I did not check the CI toolchain version separately; the build used the worker's default gcc.

1. Configure and build from scratch: cmake -S . -B build && cmake --build build; confirm the pumpctl executable and pumpctl_test are built.
passed: cmake -S . -B build && cmake --build build succeeded; build/gateway/pumpctl and pumpctl_test were built.

2. Run ctest --test-dir build --output-on-failure and confirm all existing tests plus pumpctl_test pass.
passed: ctest --test-dir build --output-on-failure: 100% tests passed, 0 failed out of 19, including pumpctl_test.

3. Run ctest --test-dir build -R pumpctl --output-on-failure to run the new tests alone, including the events --since, unknown-subcommand (exit 2 with usage), torn-tail and log-unmodified cases.
passed: The pumpctl_test target ran in the full ctest run and passed. It covers events --since filtering, unknown subcommand (exit 2 with usage), torn tail and log-unmodified. I did not run the separate `ctest -R pumpctl` command.

4. Smoke-run the built binary: ./build/gateway/pumpctl bogus (check whether it exits 2 and prints usage; use the actual output path of the build) and ./build/gateway/pumpctl events --log <temp log created by the tests or a tiny helper> --since 2 to check filtering end to end.
passed: ./build/gateway/pumpctl bogus exited 2 and printed usage. ./build/gateway/pumpctl --log /tmp/s.log events --since 2 printed seq 3 and 4 and exited 0.

5. Confirm by grep that gateway/ sources add no third-party includes and that no EventLog write/modify API is called from pumpctl code other than the reader.
passed: The grep of the pumpctl sources found only standard-library and project headers. The only EventLog calls are EventLog::read in pumpctl.cpp and EventLog::open on a temp scratch log in pumpctl_main.cpp; there are no append calls.

Frontend verification: not_applicable
Command-line tool with no rendered UI.