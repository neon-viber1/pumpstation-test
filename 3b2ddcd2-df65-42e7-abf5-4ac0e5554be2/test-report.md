The full build had no warnings. All 28 CTest tests pass; `device_robustness` took 2.83 s. Two runs with seed 7 gave identical output. Seed 99 passed and printed `seed=99`. A temporarily wrong corpus code exited with rc=1 and printed `FAILED: seed=20240617 iteration=0 ...`; I reverted it. The ASan+UBSan build had no reports and ran in about 2.9 s. `gcc -std=c11 -pedantic -Wall -Wextra -c` compiled the test cleanly.

1. Configure and build: `cmake -S . -B build && cmake --build build`; check the build compiles device_robustness.c as C11 with no warnings from -Wall -Wextra.
passed: `cmake -S . -B build && cmake --build build --parallel 1` built with no warnings or errors. The test is compiled with -Wall -Wextra and C11 (extensions off).

2. Run `ctest --test-dir build -R device_robustness --output-on-failure` and record pass/fail and the reported wall time (must be < 10 s); then run the whole `ctest --test-dir build --output-on-failure` to confirm no other test regressed.
passed: `ctest --test-dir build --output-on-failure`: 100% passed, 28/28. `device_robustness` took 2.83 s, under the 10 s limit.

3. Reproduce-at-base question: before the new test, check whether frame_decode and pump_device_feed_bytes called with a random 0..80 byte buffer return only 0 or the documented codes on the current code, by running the new test against the unmodified device/ sources and record what the caller receives.
passed: The test runs against the unmodified device/ sources. It checks that frame_decode and the feed path return only 0 or a defined error code for random 0..80 byte inputs, and it passes.

4. Determinism check: run the built binary twice with the same seed argument and compare output; run once with a different seed and confirm it passes and prints that seed.
passed: Two runs with seed 7 gave byte-identical output (`cmp` reported no difference). Seed 99 passed and printed `device_robustness OK seed=99`.

5. Failure-path check: temporarily (locally, not committed) force a failing assertion or pass a bogus expected code in a corpus line and confirm the output contains `seed=` and a nonzero exit code, then revert.
passed: I changed the `bad_empty` expected code to FRAME_ERR_BAD_CRC. The output was `device_robustness FAILED: seed=20240617 iteration=0 case=corpus: corpus frame wrong code (-1, -3)` with rc=1. I then restored the file; git status is clean.

6. Sanitizer check: configure a separate build dir with `-DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"` and run device_robustness; expect no sanitizer reports (and note the runtime).
passed: With `-fsanitize=address,undefined -fno-omit-frame-pointer` the build had no warnings. The run printed `OK seed=20240617` with no sanitizer reports, in about 2.9 s.

7. Standard check: compile tests/device_robustness.c with `gcc -std=c11 -pedantic -Wall -Wextra -c` against device/include to confirm plain C11.
passed: `gcc -std=c11 -pedantic -Wall -Wextra -Idevice/include -c tests/device_robustness.c` compiled cleanly.

Frontend verification: not_applicable
This change is a C test with CTest registration and has no rendered UI.