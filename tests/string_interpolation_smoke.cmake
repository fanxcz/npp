# Interpolated strings must compile in both backends and run identically in
# the tree interpreter and stack VM.
if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR)
  message(FATAL_ERROR "NPP_BIN and NPP_SOURCE_DIR are required")
endif()

set(SOURCE "${NPP_SOURCE_DIR}/tests/string_interpolation_smoke.npp")
set(SCRATCH "${CMAKE_BINARY_DIR}/string-interpolation-smoke")
file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}")

foreach(BACKEND native llvm)
  execute_process(
    COMMAND "${NPP_BIN}" check "${SOURCE}" --backend ${BACKEND}
    RESULT_VARIABLE rc
    OUTPUT_VARIABLE out
    ERROR_VARIABLE err
  )
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "${BACKEND} check failed:\n${out}\n${err}")
  endif()
endforeach()

foreach(MODE "" "--vm")
  execute_process(
    COMMAND "${NPP_BIN}" run "${SOURCE}" ${MODE}
    RESULT_VARIABLE rc
    OUTPUT_VARIABLE out
    ERROR_VARIABLE err
    TIMEOUT 30
  )
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "run ${MODE} failed:\n${out}\n${err}")
  endif()
  string(REPLACE "\r\n" "\n" out "${out}")
  if(NOT out MATCHES "N\\+\\+ string interpolation: PASS")
    message(FATAL_ERROR "unexpected output for ${MODE}: [${out}]")
  endif()
endforeach()

message(STATUS "N++ string interpolation: PASS")
