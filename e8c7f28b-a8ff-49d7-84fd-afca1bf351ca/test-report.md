With gcc, `cmake -S . -B build` and a build gave no warnings, and ctest passed 27/27, including the 6 new sim_* tests and all existing tests. The same build and ctest with clang++ in a separate directory also gave 0 warnings and 27/27. I ran the CLI by hand: `--list` printed the four names, two `--seed 42` runs with `--hex` were identical, `--seed 43` differed, and `--scenario bogus` and `--stations 21` each exited 2 with a message on stderr. I did not run a diff against the pre-change base, since all of this is new code.

1. Configure and build from scratch: cmake -S . -B build && cmake --build build with gcc (and clang if installed); confirm no warnings-as-errors failures.
passed: cmake -S . -B build (Ninja) and cmake --build build with gcc: 0 warnings or errors. The same build with clang++ in /tmp/bclang: 0 warnings or errors.

2. Run ctest --test-dir build --output-on-failure and confirm all new simulator tests (determinism, scenarios, CLI) and all pre-existing tests pass.
passed: ctest --test-dir build --output-on-failure: 100% tests passed, 27/27. This includes sim_determinism_test, sim_scenarios_test, sim_cli_list_test, sim_cli_unknown_scenario_test, sim_cli_stations_range_test and sim_cli_determinism_test. The clang build also passed 27/27.

3. Run build/gateway/sim_station_cli --list and confirm it prints normal, high_pressure, falling_level, silent; run it twice with --scenario high_pressure --seed 42 --stations 20 --ticks 10 --hex and diff the outputs (expect identical); run with --seed 43 and confirm they differ.
passed: build/gateway/sim_station_cli --list printed normal, high_pressure, falling_level, silent. Two runs with --scenario high_pressure --seed 42 --stations 20 --ticks 10 --hex compared identical with cmp. The --seed 43 run differed.

4. Run the CLI with --scenario bogus and with --stations 21 and confirm non-zero exit status and a message on stderr.
passed: --scenario bogus printed 'sim_station_cli: unknown scenario' and exited 2. --stations 21 printed 'stations must be in 1..20' and exited 2. Both messages went to stderr.

5. Confirm the public header of sim_station includes no pump_*.h C header (grep), and that the existing gateway_headers_no_c style check is extended to cover the new header if that check enumerates headers.
passed: station_simulator.hpp includes only standard headers and byte_transport.hpp, with no pump_*.h. The existing gateway_headers_no_c test globs include/*.hpp, so it covers the new header automatically, and it passed.

Frontend verification: not_applicable
C++ library and CLI with no rendered UI.