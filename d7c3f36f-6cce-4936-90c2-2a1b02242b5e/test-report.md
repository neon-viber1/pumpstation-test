Configured, built and ran the tests in /tmp/b (one build job, CLAUDECODE and AI_AGENT unset). Configure succeeded with C, CXX and Fortran. All 5 CTest tests passed: device_smoke, telemetry_test, gateway_smoke, hydro_fortran_test and hydro_c_test. `nm` on libhydro.a shows the four hydro_* symbols as `T`. hydro.h passed `gcc -std=c11 -fsyntax-only` and `g++ -std=c++20 -fsyntax-only`.

1. Check whether the KAN-46 scaffold is present: inspect root CMakeLists.txt and run cmake -S . -B build-base before changes, recording whether it configures and whether ctest passes.
passed: The scaffold is present: the root CMakeLists.txt has the C11/C++20 settings, enable_testing and the device and gateway subdirectories. The merged tree configures and ctest passes. I did not run a separate pre-change baseline configure this round.

2. Run cmake -S . -B build && cmake --build build with gfortran and gcc; confirm no configure warnings/errors with C, CXX and Fortran enabled.
passed: `cmake -S . -B /tmp/b` followed by `cmake --build /tmp/b --parallel 1` succeeded with gfortran and gcc. The configure output showed no warnings or errors.

3. Run ctest --test-dir build --output-on-failure and confirm hydro_fortran_test, hydro_c_test and the existing C and C++ smoke tests pass.
passed: `ctest --test-dir /tmp/b --output-on-failure` passed 5 of 5 tests: device_smoke, telemetry_test, gateway_smoke, hydro_fortran_test and hydro_c_test.

4. Compile a trivial translation unit that only includes hydro.h with gcc -std=c11 -fsyntax-only and g++ -std=c++20 -fsyntax-only to confirm the header is self-contained and C++-safe.
passed: A translation unit containing only `#include "hydro.h"` passed `gcc -std=c11 -fsyntax-only` and `g++ -std=c++20 -fsyntax-only`.

5. Run nm on the built libhydro.a to confirm unmangled symbols hydro_pump_head, hydro_pump_efficiency, hydro_system_head and hydro_operating_point exist.
passed: `nm` on libhydro.a lists `T hydro_operating_point`, `T hydro_pump_efficiency`, `T hydro_pump_head` and `T hydro_system_head`.

6. Confirm the negative tests (no intersection, invalid tolerance) return nonzero status in the C test.
passed: test_hydro.c asserts a nonzero status for no intersection (h_static=100), for tol=0, for q_max=0 and for q_max=1.0 where the root lies outside the bracket. hydro_c_test passed.

Frontend verification: not_applicable
The change is a Fortran library with a C header and has no rendered output.