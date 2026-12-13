# Smoke test for `npp build --sanitize`: the LLVM backend must link with
# ASan+UBSan and the resulting executable must run cleanly. Hosts without a
# sanitizer-capable C++ toolchain skip the test with a warning.
if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR)
  message(FATAL_ERROR "NPP_BIN and NPP_SOURCE_DIR are required")
endif()

set(SCRATCH "${CMAKE_BINARY_DIR}/sanitize-smoke")
file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}")

set(SOURCE "${NPP_SOURCE_DIR}/tests/sanitize_smoke.npp")
set(EXE "${SCRATCH}/sanitize-smoke")
execute_process(
  COMMAND "${NPP_BIN}" build "${SOURCE}" -o "${EXE}" --sanitize --backend llvm
  RESULT_VARIABLE build_rc
  OUTPUT_VARIABLE build_out
  ERROR_VARIABLE build_err
)
if(NOT build_rc EQUAL 0)
  if(build_out MATCHES "fsanitize|sanitize|sanitizer" OR build_err MATCHES "fsanitize|sanitize|sanitizer")
    message(WARNING "Sanitizer toolchain unavailable; skipping sanitize smoke test")
    return()
  endif()
  message(FATAL_ERROR "Failed to build sanitize_smoke.npp:\n${build_out}\n${build_err}")
endif()

execute_process(
  COMMAND "${EXE}"
  WORKING_DIRECTORY "${SCRATCH}"
  RESULT_VARIABLE run_rc
  OUTPUT_VARIABLE run_out
  ERROR_VARIABLE run_err
  TIMEOUT 120
)
if(NOT run_rc EQUAL 0)
  message(FATAL_ERROR "Sanitized executable exited ${run_rc}:\n${run_out}\n${run_err}")
endif()

string(REPLACE "\r\n" "\n" run_out "${run_out}")
string(REGEX REPLACE "\n+$" "" run_out "${run_out}")
if(NOT run_out MATCHES "sanitize-smoke: PASS")
  message(FATAL_ERROR "Unexpected sanitized output: [${run_out}]\n${run_err}")
endif()
message(STATUS "N++ sanitize smoke test: PASS")
