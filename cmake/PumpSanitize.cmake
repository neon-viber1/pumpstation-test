# Sanitizer policy for all pumpstation targets.
#
# PUMP_SANITIZE selects the sanitizers. The flags are defined only here and
# are applied by pump_target_sanitize(<target>), which pump_target_warnings()
# calls for every target. Flags go on C and C++ compiles and on links driven by
# the C or C++ compiler; Fortran compiles and gfortran-driven links get none.

set(PUMP_SANITIZE "none" CACHE STRING
  "Sanitizers for C and C++ targets: none, address, undefined, address+undefined, thread")
set_property(CACHE PUMP_SANITIZE PROPERTY STRINGS
  none address undefined address+undefined thread)

set(_pump_sanitize_allowed none address undefined address+undefined thread)
if(NOT PUMP_SANITIZE IN_LIST _pump_sanitize_allowed)
  list(JOIN _pump_sanitize_allowed ", " _pump_sanitize_list)
  message(FATAL_ERROR
    "Invalid PUMP_SANITIZE='${PUMP_SANITIZE}'. Allowed values: ${_pump_sanitize_list}")
endif()

set(_pump_sanitize_flags "")
if(NOT PUMP_SANITIZE STREQUAL "none")
  if(CMAKE_C_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$" AND
     CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
    if(PUMP_SANITIZE STREQUAL "address")
      set(_pump_sanitize_flags -fsanitize=address)
    elseif(PUMP_SANITIZE STREQUAL "undefined")
      set(_pump_sanitize_flags -fsanitize=undefined -fno-sanitize-recover=undefined)
    elseif(PUMP_SANITIZE STREQUAL "address+undefined")
      set(_pump_sanitize_flags -fsanitize=address,undefined -fno-sanitize-recover=undefined)
    elseif(PUMP_SANITIZE STREQUAL "thread")
      set(_pump_sanitize_flags -fsanitize=thread)
    endif()
    list(APPEND _pump_sanitize_flags -fno-omit-frame-pointer)
  else()
    message(WARNING "PUMP_SANITIZE=${PUMP_SANITIZE} is only supported with GNU/Clang C and C++ compilers; no sanitizer flags applied")
  endif()
endif()

set_property(GLOBAL PROPERTY PUMP_SANITIZE_TARGETS "")

function(pump_target_sanitize target)
  set_property(GLOBAL APPEND PROPERTY PUMP_SANITIZE_TARGETS ${target})
  if(NOT _pump_sanitize_flags)
    return()
  endif()
  get_target_property(type ${target} TYPE)
  if(type STREQUAL "INTERFACE_LIBRARY")
    return()
  endif()
  target_compile_options(${target} PRIVATE
    "$<$<COMPILE_LANGUAGE:C,CXX>:${_pump_sanitize_flags}>")
  if(type STREQUAL "EXECUTABLE" OR type MATCHES "^(SHARED|MODULE)_LIBRARY$")
    target_link_options(${target} PRIVATE
      "$<$<LINK_LANGUAGE:C,CXX>:${_pump_sanitize_flags}>")
  endif()
endfunction()
