# Golden contract against the tree-walking interpreter.
if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR)
  message(FATAL_ERROR "NPP_BIN and NPP_SOURCE_DIR are required")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/golden/cases.cmake")

set(PASS_COUNT 0)
foreach(name IN LISTS GOLDEN_CASES)
  set(src "${NPP_SOURCE_DIR}/tests/golden/${name}.npp")
  if(GOLDEN_${name}_MODE STREQUAL "check")
    execute_process(
      COMMAND "${NPP_BIN}" check "${src}"
      RESULT_VARIABLE rc OUTPUT_VARIABLE text ERROR_VARIABLE err TIMEOUT 60)
    if(rc EQUAL 0 OR NOT "${text}${err}" MATCHES "${GOLDEN_${name}_DIAG}")
      message(FATAL_ERROR "${name}: expected ${GOLDEN_${name}_DIAG}, got:\n${text}\n${err}")
    endif()
    math(EXPR PASS_COUNT "${PASS_COUNT}+1")
    continue()
  endif()

  string(REPLACE ";" "\n" expected "${GOLDEN_${name}_OUT}")
  execute_process(
    COMMAND "${NPP_BIN}" run "${src}" --interp
    RESULT_VARIABLE rc OUTPUT_VARIABLE text ERROR_VARIABLE err TIMEOUT 10)
  string(REPLACE "\r\n" "\n" text "${text}")
  string(REGEX REPLACE "\n+$" "" text "${text}")
  if(NOT rc EQUAL ${GOLDEN_${name}_EXIT} OR NOT text STREQUAL expected)
    message(FATAL_ERROR "${name} (interp) mismatch\n--- want ---\n${expected}\n--- got ---\n${text}\nrc=${rc}\n${err}")
  endif()
  math(EXPR PASS_COUNT "${PASS_COUNT}+1")
endforeach()

message(STATUS "Interpreter golden: ${PASS_COUNT} checks passed")
