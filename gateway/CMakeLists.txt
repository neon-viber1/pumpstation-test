add_library(pump_gateway STATIC src/gateway.cpp src/hydro_model.cpp src/rules_engine.cpp)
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

add_executable(rules_engine_test tests/rules_engine_test.cpp)
target_link_libraries(rules_engine_test PRIVATE pump_gateway)
target_compile_options(rules_engine_test PRIVATE -Wall -Wextra)
add_test(NAME rules_engine_test COMMAND rules_engine_test)

find_package(Threads REQUIRED)
target_sources(pump_gateway PRIVATE src/http_status.cpp src/http_server.cpp)
target_compile_options(pump_gateway PRIVATE -Wall -Wextra)

add_executable(gateway_http_test tests/http_status_test.cpp)
target_link_libraries(gateway_http_test PRIVATE pump_gateway)
target_compile_options(gateway_http_test PRIVATE -Wall -Wextra)
add_test(NAME gateway_http_test COMMAND gateway_http_test)

add_executable(gateway_http_loopback_test tests/http_loopback_test.cpp)
target_link_libraries(gateway_http_loopback_test PRIVATE pump_gateway Threads::Threads)
target_compile_options(gateway_http_loopback_test PRIVATE -Wall -Wextra)
add_test(NAME gateway_http_loopback_test COMMAND gateway_http_loopback_test)
set_tests_properties(gateway_http_loopback_test PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30)
