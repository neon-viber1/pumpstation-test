add_executable(device_robustness device_robustness.c)
target_link_libraries(device_robustness PRIVATE pumpstation::device)
set_target_properties(device_robustness PROPERTIES C_STANDARD 11
  C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
pump_target_warnings(device_robustness)
target_compile_definitions(device_robustness PRIVATE
  PUMP_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
add_test(NAME device_robustness COMMAND device_robustness)
set_tests_properties(device_robustness PROPERTIES TIMEOUT 10)
