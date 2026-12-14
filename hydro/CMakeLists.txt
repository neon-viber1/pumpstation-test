add_library(hydro STATIC src/pump_curves.f90 src/reservoir.f90)
pump_target_warnings(hydro)
target_include_directories(hydro PUBLIC include)
add_library(pumpstation::hydro ALIAS hydro)
set_target_properties(hydro PROPERTIES
  Fortran_MODULE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/modules)
if(CMAKE_Fortran_COMPILER_ID STREQUAL "GNU")
  target_compile_options(hydro PRIVATE -std=f2008)
endif()

add_executable(hydro_test_fortran tests/test_pump_curves.f90)
pump_target_warnings(hydro_test_fortran)
target_link_libraries(hydro_test_fortran PRIVATE hydro)
set_target_properties(hydro_test_fortran PROPERTIES
  Fortran_MODULE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/modules)
add_test(NAME hydro_fortran_test COMMAND hydro_test_fortran)

add_executable(hydro_test_c tests/test_hydro.c)
pump_target_warnings(hydro_test_c)
target_link_libraries(hydro_test_c PRIVATE hydro)
add_test(NAME hydro_c_test COMMAND hydro_test_c)

add_executable(hydro_test_reservoir_fortran tests/test_reservoir.f90)
pump_target_warnings(hydro_test_reservoir_fortran)
target_link_libraries(hydro_test_reservoir_fortran PRIVATE hydro)
set_target_properties(hydro_test_reservoir_fortran PROPERTIES
  Fortran_MODULE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/modules)
add_test(NAME hydro_reservoir_fortran_test COMMAND hydro_test_reservoir_fortran)

add_executable(hydro_test_reservoir_c tests/test_reservoir.c)
pump_target_warnings(hydro_test_reservoir_c)
target_link_libraries(hydro_test_reservoir_c PRIVATE hydro)
add_test(NAME hydro_reservoir_c_test COMMAND hydro_test_reservoir_c)
