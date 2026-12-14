Clean build with no warnings. Full ctest: 18/18 passed, device_robustness took 3.69 s (3.94 s total). Same seed twice gave byte-identical output; seeds 5 and 99 passed and printed their seed. Failure path: with a bogus expected code in the bad_crc corpus line, the output was 'FAILED: seed=20240617 ... corpus frame wrong code (-3, -2)' and the exit code was 1; the corpus was then restored and the test passes. ASan+UBSan build ran in 3.0 s with no reports. gcc -std=c11 -pedantic -Wall -Wextra -c compiled with exit code 0. Commands were run with CLAUDECODE and AI_AGENT unset.

1. Configure and build: `cmake -S . -B build && cmake --build build`; check the build compiles device_robustness.c as C11 with no warnings from -Wall -Wextra.
passed: cmake -S . -B build && cmake --build build --clean-first: no warnings or errors, device_robustness compiled with C_STANDARD 11, C_EXTENSIONS OFF and -Wall -Wextra. An earlier two-line -Wsign-compare warning was fixed.

2. Run `ctest --test-dir build -R device_robustness --output-on-failure` and record pass/fail and the reported wall time (must be < 10 s); then run the whole `ctest --test-dir build --output-on-failure` to confirm no other test regressed.
passed: ctest: device_robustness Passed in 3.69 s (under 10 s); whole suite 18/18 passed in 3.94 s.

3. Reproduce-at-base question: before the new test, check whether frame_decode and pump_device_feed_bytes called with a random 0..80 byte buffer return only 0 or the documented codes on the current code, by running the new test against the unmodified device/ sources and record what the caller receives.
passed: The test ran against the unmodified device/ sources (nothing under device/ was changed). Every random 0..80 byte input to frame_decode returned 0 or one of -1..-4, and pump_device_feed_bytes returned only non-negative counts within bounds; the run printed 'device_robustness OK seed=20240617'.

4. Determinism check: run the built binary twice with the same seed argument and compare output; run once with a different seed and confirm it passes and prints that seed.
passed: Seed 5 run twice gave byte-identical output (cmp equal: 'device_robustness seed=5 / OK seed=5'). Seed 99 passed and printed seed=99.

5. Failure-path check: temporarily (locally, not committed) force a failing assertion or pass a bogus expected code in a corpus line and confirm the output contains `seed=` and a nonzero exit code, then revert.
passed: With the bad_crc corpus line given expected code FRAME_ERR_TOO_LONG, the output was 'device_robustness FAILED: seed=20240617 iteration=6 case=corpus: corpus frame wrong code (-3, -2)' and the exit code was 1. The corpus was restored and the test passes again.

6. Sanitizer check: configure a separate build dir with `-DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"` and run device_robustness; expect no sanitizer reports (and note the runtime).
passed: Separate build with -fsanitize=address,undefined -fno-omit-frame-pointer: the test exited 0 with no sanitizer reports in 3.0 s.

7. Standard check: compile tests/device_robustness.c with `gcc -std=c11 -pedantic -Wall -Wextra -c` against device/include to confirm plain C11.
passed: gcc -std=c11 -pedantic -Wall -Wextra -c tests/device_robustness.c -Idevice/include: exit code 0, no diagnostics.

Frontend verification: not_applicable
C test and build change only; there is no rendered UI.