# Generic function templates: inference, monomorphization and negative diagnostics.
if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR)
  message(FATAL_ERROR "NPP_BIN and NPP_SOURCE_DIR are required")
endif()

set(SCRATCH "${CMAKE_BINARY_DIR}/generics-smoke")
file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}")

set(SOURCE "${NPP_SOURCE_DIR}/tests/regression_programs/generics.npp")
set(EXE "${SCRATCH}/generics")

execute_process(
  COMMAND "${NPP_BIN}" check "${SOURCE}" --backend llvm
  RESULT_VARIABLE check_rc OUTPUT_VARIABLE check_out ERROR_VARIABLE check_err)
if(NOT check_rc EQUAL 0)
  message(FATAL_ERROR "Generic source failed semantic check:\n${check_out}\n${check_err}")
endif()

execute_process(
  COMMAND "${NPP_BIN}" build "${SOURCE}" -o "${EXE}" --backend llvm
  RESULT_VARIABLE build_rc OUTPUT_VARIABLE build_out ERROR_VARIABLE build_err)
if(NOT build_rc EQUAL 0)
  message(FATAL_ERROR "Failed to compile generics.npp:\n${build_out}\n${build_err}")
endif()

execute_process(COMMAND "${EXE}" RESULT_VARIABLE run_rc OUTPUT_VARIABLE run_out)
if(NOT run_rc EQUAL 0)
  message(FATAL_ERROR "generics program exited ${run_rc}: ${run_out}")
endif()
string(REPLACE "\r\n" "\n" run_out "${run_out}")
string(REGEX REPLACE "\n+$" "" run_out "${run_out}")
if(NOT run_out STREQUAL "42\nN++ generics\n3")
  message(FATAL_ERROR "Unexpected generic program output: [${run_out}]")
endif()

# The builtin native backend reports templates with a stable NX3001 code.
execute_process(
  COMMAND "${NPP_BIN}" check "${SOURCE}" --backend native
  RESULT_VARIABLE native_rc OUTPUT_VARIABLE native_out ERROR_VARIABLE native_err)
set(native_combined "${native_out}\n${native_err}")
if(native_rc EQUAL 0 OR NOT native_combined MATCHES "NX3001")
  message(FATAL_ERROR "Native backend did not report NX3001 for a generic template: ${native_combined}")
endif()

# A type parameter that no argument can infer is an NX2001 semantic error.
set(NEGATIVE "${NPP_SOURCE_DIR}/tests/negative/generics_infer_error.npp")
execute_process(
  COMMAND "${NPP_BIN}" check "${NEGATIVE}"
  RESULT_VARIABLE infer_rc OUTPUT_VARIABLE infer_out ERROR_VARIABLE infer_err)
set(infer_combined "${infer_out}\n${infer_err}")
if(infer_rc EQUAL 0 OR NOT infer_combined MATCHES "cannot infer type parameter 'T'")
  message(FATAL_ERROR "Uninferable type parameter was not rejected: ${infer_combined}")
endif()

message(STATUS "N++ generics smoke test: PASS")
