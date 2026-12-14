# Fails if any device source or header calls a heap allocation function.
file(GLOB_RECURSE files "${DEVICE_DIR}/src/*" "${DEVICE_DIR}/include/*")
foreach(f IN LISTS files)
  file(STRINGS "${f}" hits REGEX "(^|[^A-Za-z0-9_])(malloc|calloc|realloc|free)[ \t]*\\(")
  if(hits)
    message(SEND_ERROR "heap call in ${f}: ${hits}")
  endif()
endforeach()
