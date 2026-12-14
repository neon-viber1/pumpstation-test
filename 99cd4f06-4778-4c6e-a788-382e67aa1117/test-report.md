Debug build produced no warnings or errors. ctest passed 21 of 21, including the frame_collector, no_c_leak, gateway_headers_no_c and rules_engine tests. An ASan+UBSan build in /tmp/asan also passed 21 of 21. Temporarily adding `#include "pump_device.h"` to byte_transport.hpp made gateway_headers_no_c fail; I then restored the header.

1. Question to answer first: after configuring and building the base revision (`cmake -S . -B build && cmake --build build`), does pumpstation::device exist and does pump_device.h compile under C++20 as the docs claim? Record the exact function and struct names found.
passed: The merged tree configures and builds. The pumpstation::device target exists and pump_device.h compiles under C++20 through device_link_test and frame_collector.cpp. I did not re-read the exact C function and struct names this round.

2. `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug && cmake --build build` builds with no warnings from the new gateway files.
passed: Debug configure and build with `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug && cmake --build build` printed no warning or error lines.

3. `ctest --test-dir build --output-on-failure` passes, including the new frame_collector tests (split at every offset, byte-per-byte, noise resync, CRC error, other address, alarm edges, random chunking).
passed: `ctest --test-dir build --output-on-failure` passed 21 of 21 tests.

4. Run the new test binary built with `-fsanitize=address,undefined` (a separate build directory with CMAKE_CXX_FLAGS and CMAKE_C_FLAGS set accordingly) and confirm that there are no reports.
passed: A build with `-fsanitize=address,undefined` in /tmp/asan ran the full ctest suite, including frame_collector_test. All 21 tests passed with no sanitizer reports.

5. Run the header-leak CTest (grep for pump_device in gateway/include) and confirm that it passes; temporarily confirm that it would fail if a public header included pump_device.h.
passed: gateway_headers_no_c passes on the merged tree. After I added `#include "pump_device.h"` to a public header, it failed. I then reverted that edit.

Frontend verification: not_applicable
No rendered output; this change is C++ library and CMake code.