add_library(pump_gateway STATIC src/gateway.cpp src/hydro_model.cpp src/frame_collector.cpp src/rules_engine.cpp)
target_include_directories(pump_gateway PUBLIC include)
target_link_libraries(pump_gateway PUBLIC pumpstation::hydro)

add_executable(gateway_smoke_test tests/smoke.cpp)
target_link_libraries(gateway_smoke_test PRIVATE pump_gateway)
add_test(NAME gateway_smoke COMMAND gateway_smoke_test)

add_executable(hydro_model_test tests/hydro_model_test.cpp)
target_link_libraries(hydro_model_test PRIVATE pump_gateway)
add_test(NAME hydro_model_cpp_test COMMAND hydro_model_test)

target_sources(pump_gateway PRIVATE src/event_log.cpp)

add_executable(event_log_test tests/event_log_test.cpp)
target_link_libraries(event_log_test PRIVATE pump_gateway)
add_test(NAME event_log_test COMMAND event_log_test)

add_executable(device_link_test tests/device_link_test.cpp)
target_link_libraries(device_link_test PRIVATE pumpstation::device)
add_test(NAME device_link_test COMMAND device_link_test)

# Device C library is an implementation detail of FrameCollector.
target_link_libraries(pump_gateway PRIVATE pumpstation::device)

add_executable(frame_collector_test tests/frame_collector_test.cpp)
target_link_libraries(frame_collector_test PRIVATE pump_gateway pumpstation::device)
target_compile_options(frame_collector_test PRIVATE -Wall -Wextra)
add_test(NAME frame_collector_test COMMAND frame_collector_test)

# Only public gateway headers visible: device include dirs are not propagated.
add_executable(no_c_leak_test tests/no_c_leak_test.cpp)
target_link_libraries(no_c_leak_test PRIVATE pump_gateway)
add_test(NAME no_c_leak_test COMMAND no_c_leak_test)

add_test(NAME gateway_headers_no_c
  COMMAND ${CMAKE_COMMAND} -DINCLUDE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/include
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/no_c_include_check.cmake)

add_executable(rules_engine_test tests/rules_engine_test.cpp)
target_link_libraries(rules_engine_test PRIVATE pump_gateway)
target_compile_options(rules_engine_test PRIVATE -Wall -Wextra)
add_test(NAME rules_engine_test COMMAND rules_engine_test)

target_sources(pump_gateway PRIVATE src/pumpctl.cpp)
add_executable(pumpctl src/pumpctl_main.cpp)
target_link_libraries(pumpctl PRIVATE pump_gateway)
target_compile_options(pumpctl PRIVATE -Wall -Wextra)

add_executable(pumpctl_test tests/pumpctl_test.cpp)
target_link_libraries(pumpctl_test PRIVATE pump_gateway)
target_compile_options(pumpctl_test PRIVATE -Wall -Wextra)
add_test(NAME pumpctl_test COMMAND pumpctl_test)
