Base strict build: the C and C++ code was clean, and only 4 Fortran test comparisons failed (-Wcompare-reals). After the fix, the gcc/gfortran default build exits 0 with 0 warning lines and ctest passes 19/19, including pump_warnings_coverage. The coverage test failed correctly when I added an uncovered target (since removed). The PUMP_WERROR=OFF build has no strict flags in its verbose output, and ctest passes 19/19. compile_commands.json shows all 22 C/C++ commands carry the strict flags and the 4 Fortran commands carry the Fortran flags. The grep for suppressions returns nothing. Clang 14 with gfortran built and passed 19/19 after the event_log fix.

1. At the base revision, configure and build with strict flags supplied via CFLAGS, CXXFLAGS and FFLAGS environment variables in a scratch build dir, and record which warnings the existing code produces and whether any appear at all (question to confirm: does current code build warning-free under these flags?).
passed: Scratch build at base with CFLAGS/CXXFLAGS/FFLAGS set to the strict flags: C and C++ had no warnings. Fortran failed with 4 -Werror=compare-reals errors (test_pump_curves.f90:11,12; test_reservoir.f90:30,41). Not warning-free.

2. cmake -S . -B build-werror && cmake --build build-werror 2>&1 | tee build.log; confirm exit 0 and grep -ci warning build.log gives 0.
passed: cmake -S . -B build-werror && cmake --build build-werror gave rc=0, and grep -ci warning on the log gave 0 (log in artifacts).

3. ctest --test-dir build-werror --output-on-failure passes all tests including the new helper-coverage check.
passed: ctest --test-dir build-werror: 100% tests passed, 0 failed out of 19, including pump_warnings_coverage.

4. cmake -S . -B build-off -DPUMP_WERROR=OFF && cmake --build build-off; confirm via cmake --build build-off -- VERBOSE=1 (or compile_commands.json with -DCMAKE_EXPORT_COMPILE_COMMANDS=ON) that no -Werror/-Wconversion flags appear, and ctest passes.
passed: -DPUMP_WERROR=OFF build with VERBOSE=1: rc=0, 0 occurrences of Werror/Wconversion/Wshadow/-pedantic; ctest 19/19 passed.

5. With -DCMAKE_EXPORT_COMPILE_COMMANDS=ON on the default build, inspect compile_commands.json: every C, C++ and Fortran compile command (Fortran compile commands may be absent from the file, so also check with VERBOSE=1) contains the expected flags for its language.
passed: compile_commands.json: all 22 C/C++ entries contain -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror. The 4 .f90 entries contain -Wall -Wextra -pedantic -std=f2008 -Werror, and the VERBOSE=1 gfortran lines match.

6. grep -rnE '#pragma (GCC|clang) diagnostic|-Wno-|diagnostic ignored' device gateway hydro tests cmake CMakeLists.txt returns nothing.
passed: grep -rnE for pragma diagnostic, -Wno- and diagnostic ignored over device gateway hydro tests cmake CMakeLists.txt returned nothing (exit 1).

7. Compare grep of all add_library/add_executable names against pump_target_warnings call sites to confirm every target is covered.
passed: 22 add_library/add_executable target definitions (excluding 2 ALIAS lines) against 22 pump_target_warnings calls (device 11, gateway 6, hydro 5). The pump_warnings_coverage test also checks this and failed on a deliberately uncovered target.

8. If clang and clang++ are installed locally, configure a build with CC=clang CXX=clang++ FC=gfortran and confirm it builds and tests clean; if not installed report that clang was unavailable.
passed: clang 14.0.6 is installed. CC=clang CXX=clang++ FC=gfortran initially exposed a -Wsign-conversion error in event_log.cpp, which I fixed. The rebuild had no warnings and ctest passed 19/19.

Frontend verification: not_applicable
Build-system and warning-fix change with no rendered output.