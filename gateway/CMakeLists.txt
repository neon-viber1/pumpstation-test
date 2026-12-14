add_library(pump_gateway STATIC src/gateway.cpp src/hydro_model.cpp src/frame_collector.cpp src/rules_engine.cpp)
pump_target_warnings(pump_gateway)
target_include_directories(pump_gateway PUBLIC include)
target_link_libraries(pump_gateway PUBLIC pumpstation::hydro)

add_executable(gateway_smoke_test tests/smoke.cpp)
pump_target_warnings(gateway_smoke_test)
target_link_libraries(gateway_smoke_test PRIVATE pump_gateway)
add_test(NAME gateway_smoke COMMAND gateway_smoke_test)

add_executable(hydro_model_test tests/hydro_model_test.cpp)
pump_target_warnings(hydro_model_test)
target_link_libraries(hydro_model_test PRIVATE pump_gateway)
add_test(NAME hydro_model_cpp_test COMMAND hydro_model_test)

target_sources(pump_gateway PRIVATE src/event_log.cpp)

add_executable(event_log_test tests/event_log_test.cpp)
pump_target_warnings(event_log_test)
target_link_libraries(event_log_test PRIVATE pump_gateway)
add_test(NAME event_log_test COMMAND event_log_test)

add_executable(device_link_test tests/device_link_test.cpp)
pump_target_warnings(device_link_test)
target_link_libraries(device_link_test PRIVATE pumpstation::device)
add_test(NAME device_link_test COMMAND device_link_test)

# Device C library is an implementation detail of FrameCollector.
target_link_libraries(pump_gateway PRIVATE pumpstation::device)

add_executable(frame_collector_test tests/frame_collector_test.cpp)
target_link_libraries(frame_collector_test PRIVATE pump_gateway pumpstation::device)
pump_target_warnings(frame_collector_test)
add_test(NAME frame_collector_test COMMAND frame_collector_test)

# Only public gateway headers visible: device include dirs are not propagated.
add_executable(no_c_leak_test tests/no_c_leak_test.cpp)
pump_target_warnings(no_c_leak_test)
target_link_libraries(no_c_leak_test PRIVATE pump_gateway)
add_test(NAME no_c_leak_test COMMAND no_c_leak_test)

add_test(NAME gateway_headers_no_c
  COMMAND ${CMAKE_COMMAND} -DINCLUDE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/include
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/no_c_include_check.cmake)

add_executable(rules_engine_test tests/rules_engine_test.cpp)
pump_target_warnings(rules_engine_test)
target_link_libraries(rules_engine_test PRIVATE pump_gateway)
add_test(NAME rules_engine_test COMMAND rules_engine_test)

find_package(Threads REQUIRED)
target_sources(pump_gateway PRIVATE src/http_status.cpp src/http_server.cpp)

add_executable(gateway_http_test tests/http_status_test.cpp)
target_link_libraries(gateway_http_test PRIVATE pump_gateway)
pump_target_warnings(gateway_http_test)
add_test(NAME gateway_http_test COMMAND gateway_http_test)

add_executable(gateway_http_loopback_test tests/http_loopback_test.cpp)
target_link_libraries(gateway_http_loopback_test PRIVATE pump_gateway Threads::Threads)
pump_target_warnings(gateway_http_loopback_test)
add_test(NAME gateway_http_loopback_test COMMAND gateway_http_loopback_test)
set_tests_properties(gateway_http_loopback_test PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30)

target_sources(pump_gateway PRIVATE src/pumpctl.cpp)
add_executable(pumpctl src/pumpctl_main.cpp)
target_link_libraries(pumpctl PRIVATE pump_gateway)
pump_target_warnings(pumpctl)

add_executable(pumpctl_test tests/pumpctl_test.cpp)
target_link_libraries(pumpctl_test PRIVATE pump_gateway)
pump_target_warnings(pumpctl_test)
add_test(NAME pumpctl_test COMMAND pumpctl_test)

# Multi-station device simulator (library + CLI). The C codec stays private.
add_library(sim_station STATIC src/station_simulator.cpp)
pump_target_warnings(sim_station)
target_include_directories(sim_station PUBLIC include)
target_link_libraries(sim_station PUBLIC pump_gateway PRIVATE pumpstation::device)

add_executable(sim_station_cli src/sim_station_main.cpp)
pump_target_warnings(sim_station_cli)
target_link_libraries(sim_station_cli PRIVATE sim_station)

add_executable(sim_determinism_test tests/sim_determinism_test.cpp)
target_link_libraries(sim_determinism_test PRIVATE sim_station)
pump_target_warnings(sim_determinism_test)
add_test(NAME sim_determinism_test COMMAND sim_determinism_test)

add_executable(sim_scenarios_test tests/sim_scenarios_test.cpp)
target_link_libraries(sim_scenarios_test PRIVATE sim_station pumpstation::device)
pump_target_warnings(sim_scenarios_test)
add_test(NAME sim_scenarios_test COMMAND sim_scenarios_test)

add_test(NAME sim_cli_list_test COMMAND sim_station_cli --list)
set_tests_properties(sim_cli_list_test PROPERTIES PASS_REGULAR_EXPRESSION
  "normal\nhigh_pressure\nfalling_level\nsilent")
add_test(NAME sim_cli_unknown_scenario_test COMMAND sim_station_cli --scenario bogus)
set_tests_properties(sim_cli_unknown_scenario_test PROPERTIES WILL_FAIL TRUE)
add_test(NAME sim_cli_stations_range_test COMMAND sim_station_cli --stations 21)
set_tests_properties(sim_cli_stations_range_test PROPERTIES WILL_FAIL TRUE)
add_test(NAME sim_cli_determinism_test
  COMMAND ${CMAKE_COMMAND} -DCLI=$<TARGET_FILE:sim_station_cli>
          -DWORK=${CMAKE_CURRENT_BINARY_DIR}
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/sim_cli_determinism.cmake)

# End-to-end demo: simulator -> FrameCollector -> RulesEngine -> EventLog.
target_sources(sim_station PRIVATE src/demo_pipeline.cpp)

add_executable(pump_demo src/pump_demo_main.cpp)
pump_target_warnings(pump_demo)
target_link_libraries(pump_demo PRIVATE sim_station)

# End-to-end tests over the scripted four-station scenario. e2e_pipeline needs
# no network and never skips; the socket part is separate and may skip (77).
add_executable(e2e_pipeline_test tests/e2e_pipeline_test.cpp)
target_link_libraries(e2e_pipeline_test PRIVATE sim_station)
pump_target_warnings(e2e_pipeline_test)
add_test(NAME e2e_pipeline COMMAND e2e_pipeline_test)
set_tests_properties(e2e_pipeline PROPERTIES TIMEOUT 30)

add_executable(e2e_http_test tests/e2e_http_test.cpp)
target_link_libraries(e2e_http_test PRIVATE sim_station Threads::Threads)
pump_target_warnings(e2e_http_test)
add_test(NAME e2e_pipeline_http_handler COMMAND e2e_http_test handler)
add_test(NAME e2e_pipeline_http_loopback COMMAND e2e_http_test loopback)
set_tests_properties(e2e_pipeline_http_handler PROPERTIES TIMEOUT 30)
set_tests_properties(e2e_pipeline_http_loopback PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30)
