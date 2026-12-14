The full configure/build/ctest sequence passed with 8/8 tests in each of three configurations: gcc/g++/gfortran, clang/clang++/gfortran, and gcc with -fsanitize=address,undefined (no sanitizer errors). The base revision also passed 7/7 tests. Builds used Ninja, as CI does, with CLAUDECODE and AI_AGENT unset.

1. First, at the base revision, check whether hydro/include/hydro.h declares hydro_forecast_levels and whether the existing C tests pass: run `cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure`. Record what the result is, and whether a pumpstation::hydro target already exists.
passed: At the base revision, hydro.h declares hydro_forecast_levels and hydro_operating_point. Configure, build and ctest passed 7/7. No pumpstation::hydro alias existed; the target was plain 'hydro'. I added the alias.

2. Run the full configure, build and ctest sequence with GCC: `CC=gcc CXX=g++ FC=gfortran cmake -S . -B build-gcc && cmake --build build-gcc && ctest --test-dir build-gcc --output-on-failure`, and confirm that hydro_model_cpp_test passes.
passed: CC=gcc CXX=g++ FC=gfortran cmake -B build-gcc -G Ninja, then build and ctest: 8/8 passed, including hydro_model_cpp_test.

3. Run the same sequence with clang (`CC=clang CXX=clang++ FC=gfortran`, in build-clang) to verify that linking works with clang++ as the C++ compiler; if clang is not installed in the worker, report that precisely.
passed: CC=clang CXX=clang++ FC=gfortran in build-clang: linked fine, 8/8 passed including hydro_model_cpp_test.

4. Run the new test under `-fsanitize=address,undefined` (a configure with CMAKE_CXX_FLAGS and CMAKE_EXE_LINKER_FLAGS set) to check that the exception paths do not touch invalid memory.
passed: Configured with CMAKE_CXX_FLAGS and CMAKE_EXE_LINKER_FLAGS set to -fsanitize=address,undefined: 8/8 passed with no sanitizer reports.

5. Check that no malloc or heap use was added to device/, and that `git diff --stat` touches only gateway/, the hydro CMake alias, the root CMakeLists.txt and docs.
passed: device/ was not touched, and grep for malloc in device/ found nothing. git diff --stat shows only CMakeLists.txt, gateway/CMakeLists.txt and hydro/CMakeLists.txt as modified. New files are gateway/README.md, hydro_model.hpp, hydro_model.cpp and hydro_model_test.cpp, all under gateway/.

Frontend verification: not_applicable
C++/Fortran library change with no rendered output.