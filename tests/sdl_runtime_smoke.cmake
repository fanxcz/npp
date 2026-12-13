# Verifies that an LLVM-built N++ program can initialize and shut down the
# SDL-backed graphics runtime. CI sets SDL_VIDEODRIVER=dummy / SDL_AUDIODRIVER=dummy.
if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR OR NOT DEFINED SDL_DIR)
  message(FATAL_ERROR "NPP_BIN, NPP_SOURCE_DIR and SDL_DIR are required")
endif()
if(WIN32)
  set(SDL_EXE "${SDL_DIR}/sdl-runtime-smoke.exe")
else()
  set(SDL_EXE "${SDL_DIR}/sdl-runtime-smoke")
endif()

execute_process(
  COMMAND "${NPP_BIN}" build "${NPP_SOURCE_DIR}/tests/sdl_runtime_smoke.npp"
    -o "${SDL_EXE}" --backend llvm
  RESULT_VARIABLE build_rc OUTPUT_VARIABLE build_out ERROR_VARIABLE build_err)
if(NOT build_rc EQUAL 0)
  message(FATAL_ERROR "SDL smoke build failed:\n${build_out}\n${build_err}")
endif()

execute_process(
  COMMAND "${SDL_EXE}"
  RESULT_VARIABLE run_rc OUTPUT_VARIABLE run_out ERROR_VARIABLE run_err)
if(NOT run_rc EQUAL 0)
  message(FATAL_ERROR "SDL smoke executable failed (exit ${run_rc}):\n${run_err}")
endif()
string(REPLACE "\r\n" "\n" run_out "${run_out}")
string(REGEX REPLACE "\n+$" "" run_out "${run_out}")
if(NOT run_out STREQUAL "true")
  message(FATAL_ERROR "SDL smoke output mismatch: [${run_out}]")
endif()

message(STATUS "N++ SDL runtime smoke: PASS")
