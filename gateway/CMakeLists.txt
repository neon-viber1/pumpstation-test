add_library(pump_gateway STATIC src/gateway.cpp)
target_include_directories(pump_gateway PUBLIC include)

add_executable(gateway_smoke_test tests/smoke.cpp)
target_link_libraries(gateway_smoke_test PRIVATE pump_gateway)
add_test(NAME gateway_smoke COMMAND gateway_smoke_test)

target_sources(pump_gateway PRIVATE src/event_log.cpp)

add_executable(event_log_test tests/event_log_test.cpp)
target_link_libraries(event_log_test PRIVATE pump_gateway)
add_test(NAME event_log_test COMMAND event_log_test)
