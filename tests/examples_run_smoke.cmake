# End-to-end example execution: build each deterministic example with both
# backends, run it, and require identical stdout and exit codes.
if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR)
  message(FATAL_ERROR "NPP_BIN and NPP_SOURCE_DIR are required")
endif()

set(EXAMPLES
    hello
    factorial
    control_flow
    else_if
    break_continue
    enums_match
    arrays
    structs
    lists_demo
)

set(SCRATCH "${CMAKE_BINARY_DIR}/examples-run-smoke")
file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}")

if(WIN32)
  set(EXE_SUFFIX ".exe")
else()
  set(EXE_SUFFIX "")
endif()

foreach(name IN LISTS EXAMPLES)
  set(source "${NPP_SOURCE_DIR}/examples/${name}.npp")
  if(NOT EXISTS "${source}")
    message(FATAL_ERROR "Example fixture is missing: ${source}")
  endif()

  set(outputs)
  set(codes)
  foreach(backend IN ITEMS native llvm)
    set(exe "${SCRATCH}/${name}-${backend}${EXE_SUFFIX}")
    execute_process(
      COMMAND "${NPP_BIN}" build "${source}" -o "${exe}" --backend "${backend}"
      RESULT_VARIABLE build_rc OUTPUT_VARIABLE build_out ERROR_VARIABLE build_err)
    if(NOT build_rc EQUAL 0)
      message(FATAL_ERROR "${name}.npp failed to build with ${backend}:\n${build_out}\n${build_err}")
    endif()

    execute_process(
      COMMAND "${exe}"
      RESULT_VARIABLE run_rc OUTPUT_VARIABLE run_out ERROR_VARIABLE run_err)
    if(NOT run_rc EQUAL 0)
      message(FATAL_ERROR "${name}.npp using ${backend} exited ${run_rc}:\n${run_err}")
    endif()
    string(REPLACE "\r\n" "\n" run_out "${run_out}")
    string(REGEX REPLACE "\n+$" "" run_out "${run_out}")
    list(APPEND outputs "${run_out}")
    list(APPEND codes "${run_rc}")
  endforeach()

  list(GET outputs 0 native_output)
  list(GET outputs 1 llvm_output)
  list(GET codes 0 native_code)
  list(GET codes 1 llvm_code)
  if(NOT native_code STREQUAL llvm_code OR NOT native_output STREQUAL llvm_output)
    message(FATAL_ERROR "Example mismatch for ${name}.npp:\n--- native ---\n${native_output}\n--- LLVM ---\n${llvm_output}")
  endif()
  message(STATUS "  PASS example run: ${name}.npp")
endforeach()

message(STATUS "N++ example run smoke: PASS")
