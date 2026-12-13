# Runs the golden contract against a compiler mode.
if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR OR NOT DEFINED GOLDEN_DIR)
  message(FATAL_ERROR "NPP_BIN, NPP_SOURCE_DIR and GOLDEN_DIR are required")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/cases.cmake")

file(MAKE_DIRECTORY "${GOLDEN_DIR}")
if(WIN32)
  set(EXE ".exe")
else()
  set(EXE "")
endif()
set(PASS_COUNT 0)

# The builtin native backend emits x86-64 only, so it is unavailable on macOS.
if(APPLE)
  set(SKIP_NATIVE TRUE)
else()
  set(SKIP_NATIVE FALSE)
endif()

foreach(name IN LISTS GOLDEN_CASES)
  set(src "${NPP_SOURCE_DIR}/tests/golden/${name}.npp")
  if(NOT EXISTS "${src}")
    message(FATAL_ERROR "missing golden case: ${src}")
  endif()

  if(GOLDEN_${name}_MODE STREQUAL "check")
    execute_process(
      COMMAND "${NPP_BIN}" check "${src}"
      RESULT_VARIABLE rc OUTPUT_VARIABLE text ERROR_VARIABLE err TIMEOUT 60)
    if(rc EQUAL 0 OR NOT "${text}${err}" MATCHES "${GOLDEN_${name}_DIAG}")
      message(FATAL_ERROR "${name}: expected diagnostic ${GOLDEN_${name}_DIAG}, got:\n${text}\n${err}")
    endif()
    math(EXPR PASS_COUNT "${PASS_COUNT}+1")
    continue()
  endif()

  string(REPLACE ";" "\n" expected "${GOLDEN_${name}_OUT}")
  foreach(backend IN LISTS GOLDEN_${name}_BACKENDS)
    if(SKIP_NATIVE AND backend STREQUAL "native")
      continue()
    endif()
    set(exe "${GOLDEN_DIR}/${name}-${backend}${EXE}")
    execute_process(
      COMMAND "${NPP_BIN}" build "${src}" -o "${exe}" --backend "${backend}"
      RESULT_VARIABLE rc OUTPUT_VARIABLE text ERROR_VARIABLE err TIMEOUT 120)
    if(NOT rc EQUAL 0)
      message(FATAL_ERROR "${name} (${backend}) build failed:\n${text}\n${err}")
    endif()

    execute_process(
      COMMAND "${exe}"
      RESULT_VARIABLE rc OUTPUT_VARIABLE text ERROR_VARIABLE err TIMEOUT 10)
    string(REPLACE "\r\n" "\n" text "${text}")
    string(REGEX REPLACE "\n+$" "" text "${text}")
    if(NOT rc EQUAL ${GOLDEN_${name}_EXIT} OR NOT text STREQUAL expected)
      message(FATAL_ERROR
        "${name} (${backend}) mismatch\n--- want ---\n${expected}\n--- got ---\n${text}\nrc=${rc}")
    endif()
    math(EXPR PASS_COUNT "${PASS_COUNT}+1")
  endforeach()
endforeach()

message(STATUS "Golden contract: ${PASS_COUNT} checks passed")
