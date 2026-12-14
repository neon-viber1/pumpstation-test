After the merge I did a fresh gcc configure and build with -Wall -Wextra, which gave no warnings. All 10 CTest tests passed, including device_crc16 and device_crc16_cpp. A clang build with -Wall -Wextra gave 0 warnings, and all 10 tests passed. An ASan+UBSan build also passed 10/10. In a scratch copy with the polynomial changed to 0xA002, device_crc16 and device_crc16_cpp failed. The scratch copy is discarded.

1. On a clean checkout of the base revision, check whether device/CMakeLists.txt, the root CMakeLists.txt and the existing smoke tests are present, and whether `cmake -S . -B build && cmake --build build && ctest --test-dir build` currently succeeds. Record what happens when crc16_modbus is referenced (does it exist yet?).
passed: Root CMakeLists.txt, device/CMakeLists.txt and the smoke tests are present. crc16_modbus exists in device/src/crc16.c. Configure, build and ctest all succeed.

2. Run `cmake -S . -B build && cmake --build build` with gcc and again with clang if available (`-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++` in a separate build dir), with -Wall -Wextra and no warnings from the new files.
passed: gcc with -Wall -Wextra built with no warnings. clang with -Wall -Wextra also built with 0 warnings.

3. Run `ctest --test-dir build --output-on-failure` and confirm that device_crc16 and the C++ header check pass alongside the existing smoke tests.
passed: ctest: 100% passed, 10/10, including device_crc16, device_crc16_cpp and device_smoke.

4. Grep device/src/crc16.c for malloc, calloc, realloc and free to confirm there are none. Temporarily change polynomial 0xA001 in a scratch copy to confirm that the test fails, to show that it has teeth, and then discard the scratch copy.
passed: grep for malloc, calloc, realloc and free in device/src/crc16.c found nothing. With 0xA001 changed to 0xA002 in a scratch copy, device_crc16 and device_crc16_cpp failed. I then discarded the copy.

5. Optionally build the test with `-fsanitize=address,undefined` in a separate build dir and run it.
passed: -fsanitize=address,undefined build in a separate directory: 10/10 tests passed.

Frontend verification: not_applicable
Library and test change in C only. No rendered output.