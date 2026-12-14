cmake_minimum_required(VERSION 3.25)
project(pumpstation LANGUAGES C CXX Fortran)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(PumpSanitize)
include(PumpWarnings)

include(CTest)
enable_testing()

add_subdirectory(device)
add_subdirectory(hydro)
add_subdirectory(gateway)
add_subdirectory(tests)

cmake_language(DEFER CALL pump_write_warning_coverage)
add_test(NAME pump_warnings_coverage
  COMMAND ${CMAKE_COMMAND}
          -DDATA=${CMAKE_BINARY_DIR}/pump_warnings_coverage_data.cmake
          -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/warnings_coverage_check.cmake)
