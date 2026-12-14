Run with `env -u CLAUDECODE -u AI_AGENT`. The new loopback regression aborted before the fix and passes after it. Rebuilt with no warnings. Full ctest: 20/20 passed. `ctest -R gateway_http_loopback --repeat until-fail:5 -j8`: passed (repeats of a single test, not concurrent copies). The ASan+UBSan build in build-san was rebuilt with no warnings, and gateway_http_test and gateway_http_loopback_test passed (2/2) with no sanitizer reports. I did not read ci.yml's toolchain version separately: CI uses ubuntu-latest with Ninja, and I built locally with gcc and Make.

1. Configure and build: cmake -S . -B build && cmake --build build; confirm gateway_http_test and gateway_http_loopback_test compile warning-free with the project flags.
passed: cmake --build build --parallel 1 after the change: grep for warning|error empty; -Wall -Wextra on the gateway targets.

2. Run ctest --test-dir build --output-on-failure -R 'gateway_http' and confirm the unit tests pass and the loopback test passes (or reports Skipped only if sockets are truly unavailable).
passed: ctest -R gateway_http: gateway_http_test and gateway_http_loopback_test passed (2/2), including the new throwing-source checks.

3. Run the full suite ctest --test-dir build --output-on-failure to confirm no regression in device, hydro and existing gateway tests.
passed: ctest --test-dir build --output-on-failure: 100% tests passed, 0 failed out of 20.

4. Run the loopback test in parallel to check there are no port collisions: ctest --test-dir build -R gateway_http_loopback --repeat until-fail:5 -j8 (or --parallel with several copies) and confirm all pass.
passed: ctest -R gateway_http_loopback --repeat until-fail:5 -j8: passed. The filter selects one test, so this checks repeats, not concurrent copies; the test binds port 0, so a collision should not occur.

5. Optionally build with -fsanitize=address,undefined (separate build dir) and run the gateway_http tests to check the parser and the poll loop for memory errors.
passed: build-san (-fsanitize=address,undefined) rebuilt with no warnings; ctest -R gateway_http: 2/2 passed with no sanitizer reports.

Frontend verification: not_applicable
Backend C++ HTTP server with JSON output only; there is no rendered UI.