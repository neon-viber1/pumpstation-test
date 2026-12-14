Built with Ninja, as CI does (cmake -S . -B build -G Ninja; cmake --build build), with CLAUDECODE and AI_AGENT unset, from a clean build dir. The build printed no warnings or errors. ctest passed 7 of 7, including the new hydro_reservoir_c_test and hydro_reservoir_fortran_test and the existing hydro_fortran_test and hydro_c_test. The tests cover linear rise, balanced flow, empty clamp, overflow clamp, recovery after empty, level0 above height, n=0 and invalid arguments. nm shows `T hydro_forecast_levels` in libhydro.a. hydro.h compiled with gcc -std=c11 and g++ -std=c++20 using -Wall -Wextra -pedantic. Mutation check: removing the per-step clamp made both new tests fail, and restoring it made all 7 pass again.

1. Configure and build from scratch: `cmake -S . -B build && cmake --build build` and confirm it completes with no Fortran/C warnings regressions and that CMake configures cleanly with C, CXX and Fortran.
passed: Clean cmake configure and build with Ninja. C, C++ and Fortran were all enabled and the build printed no warnings or errors.

2. Run `ctest --test-dir build --output-on-failure` and confirm all tests pass, including the new C reservoir test and the Fortran reservoir test, plus the pre-existing pump_curves tests.
passed: ctest --test-dir build --output-on-failure: 100% tests passed, 0 failed out of 7. This includes hydro_reservoir_c_test, hydro_reservoir_fortran_test, hydro_fortran_test and hydro_c_test.

3. Inspect the built library symbol with `nm` on the hydro library to confirm an unmangled `hydro_forecast_levels` symbol exists, and review reservoir.f90 to confirm the dummy arrays are all `(*)` assumed-size.
passed: `nm build/hydro/libhydro.a` shows `T hydro_forecast_levels`. In reservoir.f90, inflow(*), outflow(*) and out(*) are assumed-size, with no assumed-shape or allocatable arrays.

4. Compile hydro.h from a C11 translation unit and a C++20 translation unit (e.g. via the existing tests or a small include check) to confirm the header is valid in both languages.
passed: gcc -std=c11 -Wall -Wextra -pedantic and g++ -std=c++20 -Wall -Wextra -pedantic both compiled a file that includes only hydro.h with no diagnostics.

5. Confirm the C test would fail on a deliberately unclamped version by reasoning/mutating locally (e.g. temporarily remove the clamp, observe the empty and overflow tests fail, then restore).
passed: Replaced the per-step clamp with `continue`. hydro_reservoir_c_test and hydro_reservoir_fortran_test both failed. After restoring the clamp, 7 of 7 passed.

Frontend verification: not_applicable
Library and test change in Fortran and C with no rendered output.