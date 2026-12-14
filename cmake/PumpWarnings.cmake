# Strict warning policy for all pumpstation targets.
#
# PUMP_WERROR turns on strict warnings and treats them as errors. The policy is
# defined only here; every library, executable and test target must call
# pump_target_warnings(<target>).

option(PUMP_WERROR "Treat warnings as errors with strict warning flags" ON)

set_property(GLOBAL PROPERTY PUMP_WARNING_TARGETS "")

function(pump_target_warnings target)
  set_property(GLOBAL APPEND PROPERTY PUMP_WARNING_TARGETS ${target})
  pump_target_sanitize(${target})
  if(NOT PUMP_WERROR)
    return()
  endif()
  get_target_property(type ${target} TYPE)
  if(type STREQUAL "INTERFACE_LIBRARY")
    return()
  endif()
  target_compile_options(${target} PRIVATE
    "$<$<AND:$<COMPILE_LANGUAGE:C>,$<C_COMPILER_ID:GNU,Clang,AppleClang>>:-Wall;-Wextra;-Wpedantic;-Wconversion;-Wshadow;-Werror>"
    "$<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:GNU,Clang,AppleClang>>:-Wall;-Wextra;-Wpedantic;-Wconversion;-Wshadow;-Werror>"
    "$<$<AND:$<COMPILE_LANGUAGE:Fortran>,$<Fortran_COMPILER_ID:GNU>>:-Wall;-Wextra;-pedantic;-std=f2008;-Werror>")
endfunction()

# Writes the list of all real targets and the list of targets that called the
# helper, for the pump_warnings_coverage test.
function(pump_write_warning_coverage)
  set(all "")
  set(dirs ${CMAKE_SOURCE_DIR})
  while(dirs)
    list(POP_FRONT dirs dir)
    get_property(t DIRECTORY ${dir} PROPERTY BUILDSYSTEM_TARGETS)
    list(APPEND all ${t})
    get_property(sub DIRECTORY ${dir} PROPERTY SUBDIRECTORIES)
    list(APPEND dirs ${sub})
  endwhile()
  set(real "")
  foreach(t IN LISTS all)
    get_target_property(type ${t} TYPE)
    if(type MATCHES "^(STATIC_LIBRARY|SHARED_LIBRARY|MODULE_LIBRARY|OBJECT_LIBRARY|EXECUTABLE)$")
      list(APPEND real ${t})
    endif()
  endforeach()
  get_property(covered GLOBAL PROPERTY PUMP_WARNING_TARGETS)
  get_property(sanitized GLOBAL PROPERTY PUMP_SANITIZE_TARGETS)
  file(WRITE ${CMAKE_BINARY_DIR}/pump_warnings_coverage_data.cmake
    "set(PUMP_ALL_TARGETS \"${real}\")\nset(PUMP_COVERED_TARGETS \"${covered}\")\nset(PUMP_SANITIZED_TARGETS \"${sanitized}\")\n")
endfunction()
