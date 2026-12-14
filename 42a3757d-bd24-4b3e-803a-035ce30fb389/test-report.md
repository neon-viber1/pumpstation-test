Debug build had no warnings or errors. ctest: 20/20 passed, including the new frame_collector_test, no_c_leak_test and gateway_headers_no_c. A separate ASan+UBSan build of frame_collector_test ran with exit code 0 and no reports. Negative check: with `#include "pump_device.h"` temporarily added to byte_transport.hpp, no_c_leak_test failed to compile and gateway_headers_no_c failed. I then reverted the header, and the final build and ctest were clean (20/20).

1. Question to answer first: after configuring and building the base revision (`cmake -S . -B build && cmake --build build`), does pumpstation::device exist and does pump_device.h compile under C++20 as the docs claim? Record the exact function and struct names found.
passed: Base `cmake -S . -B build && cmake --build build` works. pumpstation::device is an ALIAS of pump_device in device/CMakeLists.txt. pump_device.h compiles under C++20 (pump_device_cpp_header_test passes). Names: pump_device_t, pump_device_config_t, pump_device_limit_t, pump_device_sample_t (= telemetry_sample_t), pump_device_init, pump_device_feed_bytes, pump_device_next_sample, pump_device_alarm_state, pump_device_encode_report, PUMP_DEVICE_ALARM_HIGH_PRESSURE/LOW_PRESSURE/HIGH_CURRENT/LOW_LEVEL/HIGH_LEVEL.

2. `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug && cmake --build build` builds with no warnings from the new gateway files.
passed: Debug configure and build: grep for warning/error in the build output found none (count 0).

3. `ctest --test-dir build --output-on-failure` passes, including the new frame_collector tests (split at every offset, byte-per-byte, noise resync, CRC error, other address, alarm edges, random chunking).
passed: ctest --test-dir build --output-on-failure: 100% tests passed, 0 failed out of 20. This includes frame_collector_test (whole frame, byte per read, split at every offset, back-to-back, noise, partial-prefix resync, CRC error, other address and function, alarm edges, random chunking of 50 frames).

4. Run the new test binary built with `-fsanitize=address,undefined` (a separate build directory with CMAKE_CXX_FLAGS and CMAKE_C_FLAGS set accordingly) and confirm that there are no reports.
passed: Built a separate dir with CMAKE_C_FLAGS and CMAKE_CXX_FLAGS set to -fsanitize=address,undefined -fno-sanitize-recover=all. frame_collector_test exited with rc=0 and no sanitizer reports.

5. Run the header-leak CTest (grep for pump_device in gateway/include) and confirm that it passes; temporarily confirm that it would fail if a public header included pump_device.h.
passed: gateway_headers_no_c passes on the real headers. With `#include "pump_device.h"` temporarily added to byte_transport.hpp, gateway_headers_no_c failed (1 of 20 tests failed) and no_c_leak_test failed to compile with 'pump_device.h: No such file or directory'. The change was then reverted and the final build and ctest were clean.

Frontend verification: not_applicable
C++ library and tests only; there is no rendered UI.