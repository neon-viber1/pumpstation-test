After the merge, configured and built with gcc and with clang using -Wall -Wextra. There were no warnings, and ctest passed 5 of 5 in both builds. An ASan+UBSan build also passed 5 of 5. A scratch copy with the polynomial changed to 0xA003 failed the CRC test on four cases, and I discarded the copy. A grep for malloc, calloc, realloc and free in crc16.c found nothing.

1. On a clean checkout of the base revision, check whether device/CMakeLists.txt, the root CMakeLists.txt and the existing smoke tests are present, and whether `cmake -S . -B build && cmake --build build && ctest --test-dir build` currently succeeds. Record what happens when crc16_modbus is referenced (does it exist yet?).
passed: The scaffold, device/CMakeLists.txt and the smoke tests are present. The merged tree configures, builds and passes ctest. crc16_modbus is implemented in device/src/crc16.c and declared in device/include/pump_crc16.h.

2. Run `cmake -S . -B build && cmake --build build` with gcc and again with clang if available (`-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++` in a separate build dir), with -Wall -Wextra and no warnings from the new files.
passed: gcc and clang builds with -Wall -Wextra produced no warnings.

3. Run `ctest --test-dir build --output-on-failure` and confirm that device_crc16 and the C++ header check pass alongside the existing smoke tests.
passed: ctest passed 5 of 5: device_smoke, device_crc16, device_crc16_cpp, telemetry_test and gateway_smoke.

4. Grep device/src/crc16.c for malloc, calloc, realloc and free to confirm there are none. Temporarily change polynomial 0xA001 in a scratch copy to confirm that the test fails, to show that it has teeth, and then discard the scratch copy.
passed: The grep found no allocation calls. With 0xA001 changed to 0xA003 in a scratch copy, the test failed on 4 cases and exited with code 1. The copy was discarded.

5. Optionally build the test with `-fsanitize=address,undefined` in a separate build dir and run it.
passed: The ASan+UBSan build ran ctest with 5 of 5 passing.

Frontend verification: not_applicable
C library and build files only; nothing is rendered.