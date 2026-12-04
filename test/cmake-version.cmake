cmake_minimum_required(VERSION 3.14)

function(check_version requested compatible exact unsuitable)
  set(PACKAGE_FIND_VERSION "${requested}")
  include("${VERSION_FILE}")
  if((compatible AND NOT PACKAGE_VERSION_COMPATIBLE)
      OR (NOT compatible AND PACKAGE_VERSION_COMPATIBLE)
      OR (exact AND NOT PACKAGE_VERSION_EXACT)
      OR (NOT exact AND PACKAGE_VERSION_EXACT)
      OR (unsuitable AND NOT PACKAGE_VERSION_UNSUITABLE)
      OR (NOT unsuitable AND PACKAGE_VERSION_UNSUITABLE))
    message(FATAL_ERROR "Unexpected version result for ${requested}: "
      "compatible=${PACKAGE_VERSION_COMPATIBLE}, exact=${PACKAGE_VERSION_EXACT}, "
      "unsuitable=${PACKAGE_VERSION_UNSUITABLE}")
  endif()
endfunction()

# A consumer without enabled languages has no pointer size.
check_version("${HB_VERSION}" TRUE TRUE FALSE)
set(CMAKE_SIZEOF_VOID_P "${POINTER_SIZE}")
check_version("${HB_VERSION}" TRUE TRUE FALSE)
check_version("${HB_VERSION}.0" TRUE TRUE FALSE)
check_version("0.9.0" TRUE FALSE FALSE)
check_version("${HB_VERSION}.1" FALSE FALSE FALSE)

# Reject a different architecture, even for an exact version match.
set(CMAKE_SIZEOF_VOID_P 1)
check_version("${HB_VERSION}" TRUE TRUE TRUE)
set(CMAKE_SIZEOF_VOID_P "${POINTER_SIZE}")

# Inclusive and exclusive upper bounds, including cross-major ranges.
set(PACKAGE_FIND_VERSION_RANGE TRUE)
set(PACKAGE_FIND_VERSION_RANGE_MIN INCLUDE)
set(PACKAGE_FIND_VERSION_MIN "0.9.0")
set(PACKAGE_FIND_VERSION_MAX "${HB_VERSION}")
set(PACKAGE_FIND_VERSION_RANGE_MAX INCLUDE)
check_version("0.9.0" TRUE FALSE FALSE)
set(PACKAGE_FIND_VERSION_RANGE_MAX EXCLUDE)
check_version("0.9.0" FALSE FALSE FALSE)
set(PACKAGE_FIND_VERSION_MAX "${HB_VERSION}.1")
check_version("0.9.0" TRUE FALSE FALSE)
set(PACKAGE_FIND_VERSION_MIN "${HB_VERSION}.1")
check_version("${HB_VERSION}.1" FALSE FALSE FALSE)
