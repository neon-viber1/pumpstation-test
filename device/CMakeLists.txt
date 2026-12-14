add_library(pump_device STATIC src/device.c)
target_include_directories(pump_device PUBLIC include)

add_executable(device_smoke_test tests/smoke.c)
target_link_libraries(device_smoke_test PRIVATE pump_device)
add_test(NAME device_smoke COMMAND device_smoke_test)
