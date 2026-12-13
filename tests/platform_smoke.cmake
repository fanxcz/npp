# Runs the std.platform smoke test as a native executable on the current host.
if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR)
  message(FATAL_ERROR "NPP_BIN and NPP_SOURCE_DIR are required")
endif()

set(SCRATCH "${CMAKE_BINARY_DIR}/platform-smoke")
file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}")

set(SOURCE "${NPP_SOURCE_DIR}/tests/platform_smoke.npp")
set(EXE "${SCRATCH}/platform-smoke")

execute_process(
  COMMAND "${CMAKE_COMMAND}" -E env "NPP_STD_DIR=${NPP_SOURCE_DIR}/stdlib"
          "${NPP_BIN}" build "${SOURCE}" -o "${EXE}" --backend llvm
  RESULT_VARIABLE build_rc
  OUTPUT_VARIABLE build_out
  ERROR_VARIABLE build_err
)
if(NOT build_rc EQUAL 0)
  message(FATAL_ERROR "Failed to build platform_smoke.npp:\n${build_out}\n${build_err}")
endif()

execute_process(
  COMMAND "${EXE}"
  WORKING_DIRECTORY "${SCRATCH}"
  RESULT_VARIABLE run_rc
  OUTPUT_VARIABLE run_out
  ERROR_VARIABLE run_err
)
if(NOT run_rc EQUAL 0)
  message(FATAL_ERROR "platform smoke test exited ${run_rc}:\n${run_out}\n${run_err}")
endif()

string(REPLACE "\r\n" "\n" run_out "${run_out}")
if(NOT run_out MATCHES "N\\+\\+ platform helpers: PASS")
  message(FATAL_ERROR "Unexpected platform smoke output: [${run_out}]\n${run_err}")
endif()
message(STATUS "N++ platform helpers: PASS")
