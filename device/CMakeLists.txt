add_library(pump_device STATIC src/device.c src/crc16.c src/frame.c)
pump_target_warnings(pump_device)
target_include_directories(pump_device PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_link_libraries(pump_device PUBLIC pump_telemetry pump_alarm)
add_library(pumpstation::device ALIAS pump_device)

add_executable(device_smoke_test tests/smoke.c)
pump_target_warnings(device_smoke_test)
target_link_libraries(device_smoke_test PRIVATE pump_device)
add_test(NAME device_smoke COMMAND device_smoke_test)

add_executable(device_crc16_test tests/test_crc16.c)
pump_target_warnings(device_crc16_test)
target_link_libraries(device_crc16_test PRIVATE pump_device)
add_test(NAME device_crc16 COMMAND device_crc16_test)

add_executable(device_crc16_cpp_check tests/crc16_cpp_check.cpp)
pump_target_warnings(device_crc16_cpp_check)
target_link_libraries(device_crc16_cpp_check PRIVATE pump_device)
add_test(NAME device_crc16_cpp COMMAND device_crc16_cpp_check)

add_library(pump_telemetry STATIC src/telemetry.c)
pump_target_warnings(pump_telemetry)
target_include_directories(pump_telemetry PUBLIC include)

add_executable(telemetry_test tests/telemetry_test.c)
pump_target_warnings(telemetry_test)
target_link_libraries(telemetry_test PRIVATE pump_telemetry)
add_test(NAME telemetry_test COMMAND telemetry_test)

add_executable(device_frame_test tests/frame_test.c)
pump_target_warnings(device_frame_test)
target_link_libraries(device_frame_test PRIVATE pump_device)
add_test(NAME device_frame COMMAND device_frame_test)

add_library(pump_alarm STATIC src/alarm.c)
pump_target_warnings(pump_alarm)
target_include_directories(pump_alarm PUBLIC include)

add_executable(alarm_test tests/alarm_test.c)
pump_target_warnings(alarm_test)
target_link_libraries(alarm_test PRIVATE pump_alarm)
add_test(NAME alarm_test COMMAND alarm_test)

# Public ABI tests.
add_executable(pump_device_c_test tests/pump_device_c_test.c)
pump_target_warnings(pump_device_c_test)
target_link_libraries(pump_device_c_test PRIVATE pumpstation::device)
set_target_properties(pump_device_c_test PROPERTIES C_STANDARD 11
  C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
add_test(NAME pump_device_c_test COMMAND pump_device_c_test)

add_executable(pump_device_cpp_header_test tests/pump_device_cpp_header_test.cpp)
pump_target_warnings(pump_device_cpp_header_test)
target_link_libraries(pump_device_cpp_header_test PRIVATE pumpstation::device)
set_target_properties(pump_device_cpp_header_test PROPERTIES CXX_STANDARD 20
  CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
add_test(NAME pump_device_cpp_header_test COMMAND pump_device_cpp_header_test)

# No heap in the device sources.
add_test(NAME device_no_heap
  COMMAND ${CMAKE_COMMAND} -DDEVICE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/no_heap_check.cmake)
