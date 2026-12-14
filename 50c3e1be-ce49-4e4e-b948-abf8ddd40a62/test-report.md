Built from a clean directory with CFLAGS="-Wall -Wextra -Wpedantic": no warnings. ctest passed 11/11, including the new device_frame test. The test covers round trips for 0x03, 0x06 and 0x10, empty and 32-byte payloads, the vector 01 03 00 00 00 0A C5 CD, truncation, every single-bit flip, bad function, too long, too small a buffer, null arguments and distinct codes. A separate gcc build with -fsanitize=address,undefined ran clean. The malloc/calloc/realloc/free grep over device/ found no matches. Only the default compiler and generator were used. The gcc/clang and Ninja/Makefile variants (CI uses Ninja) were not compared.

1. Configure and build: cmake -S . -B build && cmake --build build; confirm device/ compiles warning-free with -Wall -Wextra -Wpedantic.
passed: cmake -S . -B build with CFLAGS=-Wall -Wextra -Wpedantic, then cmake --build build --parallel 1. No warnings or errors in the output.

2. Run ctest --test-dir build --output-on-failure and confirm the new frame test and all existing tests pass.
passed: ctest --test-dir build --output-on-failure: 100% tests passed, 0 tests failed out of 11, including device_frame.

3. Before the fix, confirm on the base revision that pump_frame.h and frame_encode/frame_decode do not exist (question to confirm: does the build of the frame test fail for lack of the header?), then confirm the prerequisites crc16_modbus test passes.
passed: On the base revision (changes stashed) device/include has no pump_frame.h, so the frame test cannot exist or build. I did not attempt to compile it. The base build's device_crc16 and device_crc16_cpp tests both passed.

4. Run grep -rnE '\b(malloc|calloc|realloc|free)\b' device/ and confirm no matches.
passed: grep -rnE '\b(malloc|calloc|realloc|free)\b' device/ printed nothing (exit 1).

5. Optionally build the frame test with -fsanitize=address,undefined (gcc/clang) and run it to check no out-of-bounds writes in encode/decode.
passed: gcc -std=c11 -fsanitize=address,undefined -Wall -Wextra -Wpedantic on frame_test.c, frame.c and crc16.c, then ran it. Output: 'frame tests passed', with no sanitizer reports.

Frontend verification: not_applicable
C library and unit tests only; there is no rendered UI.