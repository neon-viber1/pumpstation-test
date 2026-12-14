add_library(pump_device STATIC src/device.c src/crc16.c src/frame.c)
target_include_directories(pump_device PUBLIC include)

add_executable(device_smoke_test tests/smoke.c)
target_link_libraries(device_smoke_test PRIVATE pump_device)
add_test(NAME device_smoke COMMAND device_smoke_test)

add_executable(device_crc16_test tests/test_crc16.c)
target_link_libraries(device_crc16_test PRIVATE pump_device)
add_test(NAME device_crc16 COMMAND device_crc16_test)

add_executable(device_crc16_cpp_check tests/crc16_cpp_check.cpp)
target_link_libraries(device_crc16_cpp_check PRIVATE pump_device)
add_test(NAME device_crc16_cpp COMMAND device_crc16_cpp_check)

add_library(pump_telemetry STATIC src/telemetry.c)
target_include_directories(pump_telemetry PUBLIC include)

add_executable(telemetry_test tests/telemetry_test.c)
target_link_libraries(telemetry_test PRIVATE pump_telemetry)
add_test(NAME telemetry_test COMMAND telemetry_test)

add_executable(device_frame_test tests/frame_test.c)
target_link_libraries(device_frame_test PRIVATE pump_device)
add_test(NAME device_frame COMMAND device_frame_test)

add_library(pump_alarm STATIC src/alarm.c)
target_include_directories(pump_alarm PUBLIC include)

add_executable(alarm_test tests/alarm_test.c)
target_link_libraries(alarm_test PRIVATE pump_alarm)
add_test(NAME alarm_test COMMAND alarm_test)
