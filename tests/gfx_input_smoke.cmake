# Builds and runs the focus/gamepad smoke test on the current host.
if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR)
  message(FATAL_ERROR "NPP_BIN and NPP_SOURCE_DIR are required")
endif()

set(SCRATCH "${CMAKE_BINARY_DIR}/gfx-input-smoke")
file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}")

set(SOURCE "${NPP_SOURCE_DIR}/tests/gfx_input_smoke.npp")
set(EXE "${SCRATCH}/gfx-input-smoke")

execute_process(
  COMMAND "${CMAKE_COMMAND}" -E env "NPP_STD_DIR=${NPP_SOURCE_DIR}/stdlib"
          "${NPP_BIN}" build "${SOURCE}" -o "${EXE}" --backend llvm
  RESULT_VARIABLE build_rc
  OUTPUT_VARIABLE build_out
  ERROR_VARIABLE build_err
)
if(NOT build_rc EQUAL 0)
  message(FATAL_ERROR "Failed to build gfx_input_smoke.npp:\n${build_out}\n${build_err}")
endif()

execute_process(
  COMMAND "${CMAKE_COMMAND}" -E env SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy "${EXE}"
  WORKING_DIRECTORY "${SCRATCH}"
  RESULT_VARIABLE run_rc
  OUTPUT_VARIABLE run_out
  ERROR_VARIABLE run_err
)
if(NOT run_rc EQUAL 0)
  message(FATAL_ERROR "gfx input smoke test exited ${run_rc}:\n${run_out}\n${run_err}")
endif()
if(NOT run_out MATCHES "N\\+\\+ gfx input helpers: PASS")
  message(FATAL_ERROR "Unexpected gfx input output: [${run_out}]\n${run_err}")
endif()
message(STATUS "N++ gfx input helpers: PASS")
