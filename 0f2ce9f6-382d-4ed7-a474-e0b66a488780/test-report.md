Added two regression tests to event_log_test. One sets RLIMIT_FSIZE so a write fails partway. It checks that the file size is restored, that the next append gets the next sequence, and that the file reads clean and reopens with the right next sequence. The other opens /dev/null with fsync on, so the write succeeds and fsync fails. It checks that next_sequence() advanced. Both tests fail at the previous source (4 checks failed, including the file-size and next_sequence checks) and pass with the fix. After the fix: default build 3/3 passed. ASan+UBSan build 3/3 passed with no sanitizer output. g++ and clang++ builds with -Wall -Wextra gave 0 warnings and 3/3 passed. The API audit is unchanged. I did not run CI's Ninja generator.

1. Confirm the scaffold: `test -f CMakeLists.txt && test -f gateway/CMakeLists.txt` and `grep -n add_subdirectory CMakeLists.txt`.
passed: Root CMakeLists.txt and gateway/CMakeLists.txt exist, and the root file calls add_subdirectory(device) and add_subdirectory(gateway). Nothing in this area changed this round.

2. Build and test: `cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure`; all tests, including event_log_test and the existing C and C++ smoke tests, must pass.
passed: cmake -S . -B build, cmake --build build, ctest: 3/3 passed (device_smoke, gateway_smoke, event_log_test), re-run after the fix.

3. Rebuild with sanitizers and rerun the tests: `cmake -S . -B build-asan -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' -DCMAKE_C_FLAGS='-fsanitize=address,undefined' && cmake --build build-asan && ctest --test-dir build-asan --output-on-failure`.
passed: build-asan with -fsanitize=address,undefined: 3/3 passed, no sanitizer reports, including the new tests.

4. Build with both compilers if available (`-DCMAKE_CXX_COMPILER=g++` and `clang++`) with `-Wall -Wextra` and confirm there are no warnings in event_log.*.
passed: g++ and clang++ with -Wall -Wextra: 0 warning lines in each build, 3/3 tests passed in each.

5. API audit: `grep -nEi 'remove|erase|delete|truncate|rewrite|update|seek' gateway/event_log.hpp` must show no public mutation API (only `= delete` on copy operations); confirm that the truncation of the invalid tail exists only in a private or anonymous-namespace code path in event_log.cpp.
passed: The grep of event_log.hpp matches only the comment and the two `= delete` copy operations. In event_log.cpp the only truncation calls are resize_file in discard_tail (anonymous namespace, called from open) and ftruncate inside append's failure path. Neither is exposed in the public API.

6. Manual spot check: run the test binary, then `printf` a partial line onto a log created by a small test and confirm the tests cover this case (test 4); confirm no stray files remain in the temp directory after the run.
passed: The torn-tail test appends a partial line with a raw binary ofstream and covers recovery: read returns 3 records with clean_end=false, then open and append yields sequence 4 and the file reads clean. The binary printed 'event_log_test ok', and no pump10-* directory remains in /tmp.

Frontend verification: not_applicable
Backend C++ library with no rendered output.