Baseline configure/build/ctest passed (2/2). After the change, ctest passes 4/4 (device_smoke, gateway_smoke, hydro_fortran_test, hydro_c_test). One initial failure was my own C test (root-near-q_max case used a q_max just below the root); fixed the test. Header syntax checks passed with gcc -std=c11 and g++ -std=c++20. nm shows the four hydro_* symbols unmangled.

1. Check whether the KAN-46 scaffold is present: inspect root CMakeLists.txt and run cmake -S . -B build-base before changes, recording whether it configures and whether ctest passes.
passed: KAN-46 scaffold present (root CMakeLists.txt with C/CXX, device, gateway). cmake -S . -B build-base configured, built, ctest 2/2 passed.

2. Run cmake -S . -B build && cmake --build build with gfortran and gcc; confirm no configure warnings/errors with C, CXX and Fortran enabled.
passed: cmake -S . -B build with C CXX Fortran configured cleanly (gfortran 12.2); cmake --build build --parallel 1 built all targets with no warnings or errors.

3. Run ctest --test-dir build --output-on-failure and confirm hydro_fortran_test, hydro_c_test and the existing C and C++ smoke tests pass.
passed: ctest --test-dir build --output-on-failure: 100% passed, 4/4 including hydro_fortran_test, hydro_c_test, device_smoke, gateway_smoke.

4. Compile a trivial translation unit that only includes hydro.h with gcc -std=c11 -fsyntax-only and g++ -std=c++20 -fsyntax-only to confirm the header is self-contained and C++-safe.
passed: gcc -std=c11 -fsyntax-only and g++ -std=c++20 -fsyntax-only on a TU including only hydro.h succeeded.

5. Run nm on the built libhydro.a to confirm unmangled symbols hydro_pump_head, hydro_pump_efficiency, hydro_system_head and hydro_operating_point exist.
passed: nm build/hydro/libhydro.a lists T hydro_operating_point, hydro_pump_efficiency, hydro_pump_head, hydro_system_head.

6. Confirm the negative tests (no intersection, invalid tolerance) return nonzero status in the C test.
passed: test_hydro.c asserts nonzero status for no intersection (h_static=100), tol=0, q_max=0 and q_max=1 (no bracket); hydro_c_test passes.

Frontend verification: not_applicable
Numerical library and build changes only; no rendered UI.