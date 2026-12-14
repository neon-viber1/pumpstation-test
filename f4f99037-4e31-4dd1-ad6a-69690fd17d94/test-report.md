Base: cmake configure, build and ctest passed (2 smoke tests). Gcc with -Wall -Wextra -Werror: build clean, 4/4 tests pass. Clang with the same flags: clean, 4/4 pass. ASan+UBSan build: 4/4 pass. Grep for malloc, calloc, realloc and free in crc16.c found nothing. Mutant with poly 0xA002 made the unit test fail on 4 assertions (exit 1). The unit test covers empty buffer, NULL with len 0, 01 03 00 00 00 0A -> 0xCDC5 (wire C5 CD), "123456789" -> 0x4B37, 02 07 -> 0x1241, and a frame with its CRC appended giving 0x0000.

1. On a clean checkout of the base revision, check whether device/CMakeLists.txt, the root CMakeLists.txt and the existing smoke tests are present, and whether `cmake -S . -B build && cmake --build build && ctest --test-dir build` currently succeeds. Record what happens when crc16_modbus is referenced (does it exist yet?).
passed: Base has root CMakeLists.txt, device/CMakeLists.txt, device/tests/smoke.c and gateway smoke test. cmake -S . -B /tmp/b0 && build && ctest passed 2/2. crc16_modbus did not exist at base (no header or source).

2. Run `cmake -S . -B build && cmake --build build` with gcc and again with clang if available (`-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++` in a separate build dir), with -Wall -Wextra and no warnings from the new files.
passed: gcc and clang (separate build dirs) with -Wall -Wextra -Werror built with no warnings or errors.

3. Run `ctest --test-dir build --output-on-failure` and confirm that device_crc16 and the C++ header check pass alongside the existing smoke tests.
passed: ctest passed 4/4 with gcc and clang: device_smoke, device_crc16, device_crc16_cpp and gateway_smoke.

4. Grep device/src/crc16.c for malloc, calloc, realloc and free to confirm there are none. Temporarily change polynomial 0xA001 in a scratch copy to confirm that the test fails, to show that it has teeth, and then discard the scratch copy.
passed: grep for malloc, calloc, realloc and free in device/src/crc16.c returned no matches. A scratch copy with poly 0xA002 failed the unit test on 4 assertions (exit 1); scratch copy was in /tmp and discarded.

5. Optionally build the test with `-fsanitize=address,undefined` in a separate build dir and run it.
passed: Build with -fsanitize=address,undefined in /tmp/s: ctest passed 4/4 with no sanitizer reports.

Frontend verification: not_applicable
C library and CTest changes only; nothing renders.