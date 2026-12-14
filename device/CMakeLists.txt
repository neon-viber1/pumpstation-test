add_library(pump_device STATIC src/device.c)
target_include_directories(pump_device PUBLIC include)

add_executable(device_smoke_test tests/smoke.c)
target_link_libraries(device_smoke_test PRIVATE pump_device)
add_test(NAME device_smoke COMMAND device_smoke_test)

add_library(pump_telemetry STATIC src/telemetry.c)
target_include_directories(pump_telemetry PUBLIC include)

add_executable(telemetry_test tests/telemetry_test.c)
target_link_libraries(telemetry_test PRIVATE pump_telemetry)
add_test(NAME telemetry_test COMMAND telemetry_test)
