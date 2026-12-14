cmake_minimum_required(VERSION 3.25)
project(pumpstation LANGUAGES C CXX Fortran)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)
enable_testing()

add_subdirectory(device)
add_subdirectory(hydro)
add_subdirectory(gateway)
add_subdirectory(tests)
