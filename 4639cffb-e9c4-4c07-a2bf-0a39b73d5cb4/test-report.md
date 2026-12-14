All builds and tests ran with CLAUDECODE and AI_AGENT unset.
- **Baseline at base:** 18/18 ctest passed. `loadRules` rejected `kind=forecast_overflow` with `rules config line 2: unknown kind 'forecast_overflow'`.
- **Reproduced before the fix:** the new test for the NaN-level case failed with the earlier code (`rules_engine_test.cpp:299`, expected 1 event, got 0).
- **After the change, gcc:** 18/18 passed. The new `rules_engine_test` cases cover crossing in k steps, no crossing, stopped pump, low limit, already beyond, inflow estimate, cooldown/disabled/station, config errors, NaN or infinite flow, and a NaN-level sample before a valid one.
- **Direct run:** `ctest -R rules_engine -V` printed `fo: predicted high level limit in 1020.0 s (step 17)` and `rules_engine_test: all passed`.
- **clang + gfortran:** a separate build directory passed 18/18 with no warnings.

1. First confirm baseline: configure and build at the base revision (cmake -S . -B build && cmake --build build) and run ctest --test-dir build --output-on-failure to confirm existing tests pass and that a rule with kind=forecast_overflow is currently rejected by loadRules (record what the caller actually receives).
passed: At the base, cmake configure and build succeeded and ctest passed 18/18. A program calling `loadRules` with `kind=forecast_overflow` received `std::invalid_argument`: `rules config line 2: unknown kind 'forecast_overflow'`.

2. After the change: cmake --build build and ctest --test-dir build --output-on-failure; all new forecast-rule tests (cross in k steps, no crossing, stopped pump, low limit, already beyond, cooldown/disabled, config errors) must pass.
passed: After the change, `cmake --build build` and `ctest --test-dir build` passed 18/18. All new forecast tests passed, including the added NaN/infinite flow and NaN-baseline regression tests.

3. Run the new test executable directly via ctest -R <forecast test name> -V to inspect the event message text with the predicted time.
passed: `ctest --test-dir build -R rules_engine -V` printed `fo: predicted high level limit in 1020.0 s (step 17)` and `rules_engine_test: all passed`.

4. Build the gateway tests with both gcc and clang (CC/CXX variables, separate build dirs) if clang is available, with gfortran as the Fortran compiler.
passed: With `CC=clang CXX=clang++ FC=gfortran`, configuring and building in `/tmp/bclang` gave no warnings, and ctest passed 18/18.

Frontend verification: not_applicable
Backend C++ rules engine change with no rendered output.