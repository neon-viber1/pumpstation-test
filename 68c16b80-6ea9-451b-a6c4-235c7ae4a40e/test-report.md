Configured and built with gcc and with clang, using -Wall -Wextra, in separate build dirs. Neither build gave warnings. ctest passed 7/7 in each (device_smoke, device_crc16, device_crc16_cpp, telemetry_test, gateway_smoke, hydro_fortran_test, hydro_c_test). A scratch copy of crc16.c with the polynomial changed to 0xA002 failed 4 assertions, and I discarded it. A build with -fsanitize=address,undefined ran clean. crc16.c contains no malloc, calloc, realloc or free.

1. On a clean checkout of the base revision, check whether device/CMakeLists.txt, the root CMakeLists.txt and the existing smoke tests are present, and whether `cmake -S . -B build && cmake --build build && ctest --test-dir build` currently succeeds. Record what happens when crc16_modbus is referenced (does it exist yet?).
passed: The root CMakeLists.txt, device/CMakeLists.txt and the smoke tests are present, and the build and tests pass. crc16_modbus exists in device/src/crc16.c and is declared in device/include/pump_crc16.h.

2. Run `cmake -S . -B build && cmake --build build` with gcc and again with clang if available (`-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++` in a separate build dir), with -Wall -Wextra and no warnings from the new files.
passed: The gcc and clang builds with -Wall -Wextra completed with no warnings.

3. Run `ctest --test-dir build --output-on-failure` and confirm that device_crc16 and the C++ header check pass alongside the existing smoke tests.
passed: ctest passed 7/7 with both compilers, including device_crc16 and device_crc16_cpp alongside the smoke tests.

4. Grep device/src/crc16.c for malloc, calloc, realloc and free to confirm there are none. Temporarily change polynomial 0xA001 in a scratch copy to confirm that the test fails, to show that it has teeth, and then discard the scratch copy.
passed: grep for malloc, calloc, realloc and free in crc16.c returned nothing. With the polynomial changed to 0xA002 in a scratch copy, the test failed 4 assertions (exit 1).

5. Optionally build the test with `-fsanitize=address,undefined` in a separate build dir and run it.
passed: The test built with -fsanitize=address,undefined and ran with exit 0 and no reports.

Frontend verification: not_applicable
The change is C library code with no rendered output.