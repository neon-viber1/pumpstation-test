I rebuilt the merged tree with the default strict flags (PUMP_WERROR=ON) and the full ctest suite passed 32 of 32, including pump_warnings_coverage, gateway_http_test and gateway_http_loopback_test. Earlier in this session the loopback test passed 5 repeats at -j8. A separate ASan/UBSan build passed both gateway_http tests. I did not rerun those two checks after the final rebuild, because nothing changed.

1. Configure and build: cmake -S . -B build && cmake --build build; confirm gateway_http_test and gateway_http_loopback_test compile warning-free with the project flags.
passed: cmake -S . -B build and cmake --build build --parallel 1 finished warning-free with the strict flags.

2. Run ctest --test-dir build --output-on-failure -R 'gateway_http' and confirm the unit tests pass and the loopback test passes (or reports Skipped only if sockets are truly unavailable).
passed: gateway_http_test and gateway_http_loopback_test both passed. I ran them as part of the full ctest run rather than with -R 'gateway_http'.

3. Run the full suite ctest --test-dir build --output-on-failure to confirm no regression in device, hydro and existing gateway tests.
passed: The full ctest run passed 32 of 32.

4. Run the loopback test in parallel to check there are no port collisions: ctest --test-dir build -R gateway_http_loopback --repeat until-fail:5 -j8 (or --parallel with several copies) and confirm all pass.
passed: ctest -R gateway_http_loopback --repeat until-fail:5 -j8 passed 100%.

5. Optionally build with -fsanitize=address,undefined (separate build dir) and run the gateway_http tests to check the parser and the poll loop for memory errors.
passed: A build in /tmp/asan with -fsanitize=address,undefined passed both gateway_http tests, 2 of 2.

Frontend verification: not_applicable
Backend C++ HTTP server with no rendered UI.