- **Base revision:** configuring with `-DPUMP_SANITIZE=address+undefined` reports the variable as unused.
- **gcc `asan-ubsan` preset:** configure, build and `ctest --preset asan-ubsan` passed 30/30 with no sanitizer reports.
- **`dev` and `werror` presets:** both built with 0 warning lines and passed 30/30.
- **`pump_warnings_coverage`:** passed in the `dev` and `asan-ubsan` builds.
- **clang with gfortran:** the first link failed because the clang ASan runtime was missing. After I installed `libclang-rt-14-dev`, the build passed 30/30.
- **`PUMP_SANITIZE` variants:** `none`, `address`, `undefined` and `thread` built and passed. The `none`, `address` and `undefined` builds passed 29/29 without `device_robustness`, and a second run passed 30/30. The `thread` run excluded `device_robustness` and passed 29/29.
- **Invalid value:** `bogus` fails configure with "Invalid PUMP_SANITIZE='bogus'. Allowed values: none, address, undefined, address+undefined, thread".
- **Verbose link lines (`asan-ubsan`):** `-fsanitize=address,undefined` is on C and C++ compiles and on links of executables that link `libhydro.a`, such as `hydro_test_c`. The gfortran-linked Fortran test executables have no sanitizer flags. I did not check the gfortran compile commands separately.
- **Sanitizer sanity check:** a throwaway program outside the repository, built with the same flags as the preset (`-fsanitize=address,undefined -fno-sanitize-recover=undefined`), is reported as a heap-buffer-overflow by AddressSanitizer. This shows the flags detect defects when a defect exists.

1. First, check the base revision: configure with -DPUMP_SANITIZE=address+undefined (the option should not exist yet), then, with the helper in place but before any fixes, build and run ctest with the asan-ubsan configuration and record whether any test fails and the sanitizer reports; use the results to decide which defects are real.
passed: At the base revision, `-DPUMP_SANITIZE=address+undefined` was reported as an unused variable. With the helper in place, gcc `asan-ubsan` passed 30/30 tests with no sanitizer reports, so no defects were found.

2. Run cmake --preset dev, cmake --build --preset dev, ctest --preset dev, and the same for werror, to confirm that the default builds have zero warnings and pass.
passed: `dev` and `werror` presets: configure, build and ctest. Both had 0 warning lines and passed 30/30.

3. Run cmake --preset asan-ubsan && cmake --build --preset asan-ubsan && ctest --preset asan-ubsan with gcc (CC=gcc CXX=g++ FC=gfortran), and repeat with clang/clang++ plus gfortran if clang is installed, via a separate build directory.
passed: gcc: `cmake --preset asan-ubsan`, build and `ctest --preset asan-ubsan` passed 30/30. clang/clang++ plus gfortran in `build-clang` with `address+undefined` passed 30/30 after I installed `libclang-rt-14-dev`; the missing ASan runtime was an environment gap.

4. Configure with each of none, address, undefined and thread (build and run a subset of ctest for thread) and with an invalid value such as -DPUMP_SANITIZE=bogus, to confirm that the invalid value fails configure with the message.
passed: `none`, `address` and `undefined` built and passed. `thread` built and passed 29/29 without `device_robustness`. `bogus` failed configure with 'Invalid PUMP_SANITIZE='bogus'. Allowed values: none, address, undefined, address+undefined, thread'.

5. Inspect compile_commands or the link lines (cmake --build --preset asan-ubsan --verbose) to confirm that -fsanitize flags appear on C and C++ targets and on the link of executables that link the Fortran library, and not on gfortran compiles.
passed: Verbose build: `-fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer` is on C and C++ compiles and on links such as hydro_test_c (links libhydro.a with -lgfortran) and the gateway executables. The gfortran links, such as hydro_test_fortran, have no sanitizer flags. I did not inspect the gfortran compile commands separately.

6. Run the new regression tests for each defect against the pre-fix code (git stash of the fix) under asan-ubsan to confirm they fail, then with the fix to confirm they pass.
incorrect: This check assumes the sanitizers find a defect, which has no regression test to run against pre-fix code. Observed: gcc and clang `address+undefined` runs of the existing suite reported nothing (30/30 passed), so there is no defect and no fix to stash. Inventing one would be wrong. I verified instead that the preset flags do detect a defect: a throwaway program outside the repository, built with the same flags, aborts with an AddressSanitizer heap-buffer-overflow.

7. Run ctest -R pump_warnings_coverage in the dev and asan-ubsan builds.
passed: `ctest -R pump_warnings_coverage` passed in the `dev` and `asan-ubsan` builds.

Frontend verification: not_applicable
Build-system change only; there is no rendered output.