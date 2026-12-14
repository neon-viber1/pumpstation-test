Build and tests ran with CLAUDECODE and AI_AGENT unset. The base run was gcc, the after-change run was gcc, and the third run used clang with gfortran.
- Baseline at base: 18/18 ctest passed. A `forecast_overflow` rule was rejected by `loadRules` with `rules config line 2: unknown kind 'forecast_overflow'`.
- After the change (gcc): 18/18 passed. The new `rules_engine_test` cases cover:
  - a crossing at step 17 (1020 s) with the pump stopped, and no event with the horizon cut to 16 steps;
  - no crossing for low inflow, and for a pump running at the inflow rate;
  - a low-limit crossing and an already-beyond level (time 0);
  - the inflow estimate, cooldown, disabled rule, station filter and non-finite sample;
  - config parsing and error line numbers.
- `ctest -R rules_engine -V` printed `fo: predicted high level limit in 1020.0 s (step 17)` and `rules_engine_test: all passed`.
- clang++ with gfortran in a separate build directory: 18/18 passed, no warnings.

1. First confirm baseline: configure and build at the base revision (cmake -S . -B build && cmake --build build) and run ctest --test-dir build --output-on-failure to confirm existing tests pass and that a rule with kind=forecast_overflow is currently rejected by loadRules (record what the caller actually receives).
passed: At the base, cmake configure and build succeeded and ctest passed 18/18. A small program calling `RulesEngine::loadRules` on a file with `kind=forecast_overflow` received `std::invalid_argument`: `rules config line 2: unknown kind 'forecast_overflow'`.

2. After the change: cmake --build build and ctest --test-dir build --output-on-failure; all new forecast-rule tests (cross in k steps, no crossing, stopped pump, low limit, already beyond, cooldown/disabled, config errors) must pass.
passed: After the change, `cmake --build build` and `ctest --test-dir build --output-on-failure` passed 18/18. The new forecast cases in `rules_engine_test` all passed: crossing in k steps, no crossing, stopped pump, low limit, already beyond, cooldown/disabled/station, and config errors.

3. Run the new test executable directly via ctest -R <forecast test name> -V to inspect the event message text with the predicted time.
passed: `ctest --test-dir build -R rules_engine -V` printed `fo: predicted high level limit in 1020.0 s (step 17)` and `rules_engine_test: all passed`.

4. Build the gateway tests with both gcc and clang (CC/CXX variables, separate build dirs) if clang is available, with gfortran as the Fortran compiler.
passed: With `CC=clang CXX=clang++ FC=gfortran`, configuring into `/tmp/bclang` and building gave no warnings. ctest passed 18/18.

Frontend verification: not_applicable
Backend C++ rules engine change with no rendered output.