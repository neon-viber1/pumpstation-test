gcc/g++ build plus ctest passed 2/2. clang/clang++ build plus ctest passed 2/2. The Ninja generator, which CI uses, passed 2/2. The verbose build showed -std=c11 and -std=c++20, with no gnu variants. With device_smoke temporarily forced to fail, ctest reported 1 failed out of 2; after reverting it passed 2/2. git status --ignored listed build/ and build-clang/ as ignored (!!), not untracked. The build dirs were removed afterwards.

1. In a clean checkout run: cmake -S . -B build -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ && cmake --build build && ctest --test-dir build --output-on-failure; confirm 2/2 tests pass.
passed: cmake -S . -B build -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++; cmake --build build; ctest --test-dir build: 100% tests passed, 0 failed out of 2

2. Repeat with a fresh build dir (build-clang) using clang/clang++ if installed, otherwise record it as unavailable.
passed: clang 'build-clang' dir with clang/clang++ built; ctest: 2/2 passed

3. Check that extensions are off and standards applied: run cmake --build build -- VERBOSE=1 (or inspect build/compile_commands via CMAKE_EXPORT_COMPILE_COMMANDS) and confirm -std=c11 and -std=c++20 (not gnu11/gnu++20).
passed: VERBOSE=1 build showed -std=c11 for device C files and -std=c++20 for gateway C++ files; no gnu variants

4. Negative check: temporarily make a smoke test return 1 and confirm ctest reports a failure, then revert.
passed: Inverted device smoke test: ctest reported device_smoke Failed, 50% passed; reverted and rebuilt, 2/2 passed

5. Run git status --ignored (or git check-ignore build) after a build to confirm the build directory is ignored and not listed as untracked.
passed: git status --short --ignored showed '!! build/' and '!! build-clang/', neither listed as untracked

6. Confirm ls shows device gateway hydro tests docs and the README section commands match what was run.
passed: ls shows device gateway hydro tests docs; the README commands (cmake -S . -B build; cmake --build build; ctest --test-dir build --output-on-failure) are the ones run

Frontend verification: not_applicable
Build scaffold only; there is no rendered UI.