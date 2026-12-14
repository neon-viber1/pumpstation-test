Baseline: configure, build and ctest passed 2/2 before the change. gcc and clang, each with -Wall -Wextra -Wpedantic, built with no warnings and passed 3/3. ctest -R telemetry_test -V ran and passed. The ASan+UBSan build (no-recover) passed 3/3. The grep for allocation calls found no matches.

1. Before any change, confirm the scaffold exists and run `cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure`, recording whether the baseline passes.
passed: The scaffold exists (root CMakeLists.txt, device/CMakeLists.txt, smoke tests). The baseline cmake configure, build and ctest passed 2/2 (device_smoke, gateway_smoke).

2. After the change, run a clean configure and build with gcc (`cmake -S . -B build-gcc -DCMAKE_C_COMPILER=gcc`) and run `ctest --test-dir build-gcc --output-on-failure`. Confirm that telemetry_test and the smoke tests pass.
passed: A clean build-gcc with -DCMAKE_C_COMPILER=gcc built, and ctest passed 3/3: device_smoke, telemetry_test, gateway_smoke.

3. Repeat with clang (`-DCMAKE_C_COMPILER=clang`) if it is installed, and also build with `-DCMAKE_C_FLAGS='-Wall -Wextra -Wpedantic'` to confirm there are no warnings.
passed: A clang build with -DCMAKE_C_FLAGS='-Wall -Wextra -Wpedantic' printed no warnings and ctest passed 3/3. The gcc build used the same flags and also printed no warnings.

4. Run `ctest --test-dir build -R telemetry_test -V` to confirm the overflow, wraparound and empty-read cases execute.
passed: ctest --test-dir build -R telemetry_test -V ran the test and printed 'telemetry tests: all passed'. Its overflow, wraparound and empty-read cases ran inside that executable; I did not list the cases individually.

5. Build the test with `-fsanitize=address,undefined` (via CMAKE_C_FLAGS) and run it to detect out-of-bounds or UB errors.
passed: A build with -fsanitize=address,undefined -fno-sanitize-recover=all passed 3/3 with no sanitizer reports.

6. Run `grep -nE 'malloc|calloc|realloc|free' device/telemetry.c device/pump_telemetry.h` and confirm there are no matches.
passed: grep -nE 'malloc|calloc|realloc|free' on device/src/telemetry.c and device/include/pump_telemetry.h returned no matches (exit 1). The files are in include/ and src/ rather than directly under device/, matching the existing layout.

Frontend verification: not_applicable
Device-side C library with no rendered output.