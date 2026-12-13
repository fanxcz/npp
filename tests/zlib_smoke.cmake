if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR)
  message(FATAL_ERROR "NPP_BIN and NPP_SOURCE_DIR are required")
endif()

set(SOURCE "${NPP_SOURCE_DIR}/tests/regression_programs/zlib.npp")
set(SCRATCH "${CMAKE_BINARY_DIR}/zlib-smoke")
file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}")
if(WIN32)
  set(EXE "${SCRATCH}/zlib_smoke.exe")
else()
  set(EXE "${SCRATCH}/zlib_smoke")
endif()

execute_process(
  COMMAND "${NPP_BIN}" build "${SOURCE}" -o "${EXE}" --backend llvm
  RESULT_VARIABLE build_rc
  OUTPUT_VARIABLE build_out
  ERROR_VARIABLE build_err
  TIMEOUT 120
)
if(NOT build_rc EQUAL 0)
  message(FATAL_ERROR "zlib smoke build failed:\n${build_out}\n${build_err}")
endif()

execute_process(
  COMMAND "${EXE}"
  RESULT_VARIABLE run_rc
  OUTPUT_VARIABLE run_out
  ERROR_VARIABLE run_err
  TIMEOUT 30
)
if(NOT run_rc EQUAL 0)
  message(FATAL_ERROR "zlib smoke executable failed (${run_rc}):\n${run_out}\n${run_err}")
endif()

string(REPLACE "\r\n" "\n" run_out "${run_out}")
string(REGEX REPLACE "\n+$" "" run_out "${run_out}")
if(run_out STREQUAL "zlib unavailable: skipped")
  message(STATUS "N++ zlib smoke test: SKIPPED (system zlib runtime is unavailable)")
elseif(run_out STREQUAL "zlib tests: PASS")
  message(STATUS "N++ zlib smoke test: PASS")
else()
  message(FATAL_ERROR "Unexpected zlib smoke output: [${run_out}]\n${run_err}")
endif()
