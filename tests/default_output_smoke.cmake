# A directly invoked .npp file must produce its binary next to the source,
# not in the process working directory (which is often C:\Windows\system32
# when launched through the Windows file association).
if(NOT DEFINED NPP_BIN)
  message(FATAL_ERROR "NPP_BIN is required")
endif()

if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
  message(STATUS "default output smoke skipped: builtin native backend unavailable on macOS")
  return()
endif()

if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
  set(TEMP_ROOT "$ENV{TEMP}")
  set(EXE_SUFFIX ".exe")
else()
  set(TEMP_ROOT "/tmp")
  set(EXE_SUFFIX "")
endif()
if(TEMP_ROOT STREQUAL "")
  message(FATAL_ERROR "cannot determine a temporary directory")
endif()

set(SCRATCH "${TEMP_ROOT}/npp-default-output-smoke")
file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}/source" "${SCRATCH}/unrelated-cwd")

set(SOURCE "${SCRATCH}/source/hello.npp")
file(WRITE "${SOURCE}" "fn main() { print(42) }\n")

execute_process(
  COMMAND "${NPP_BIN}" build "${SOURCE}" --backend native
  WORKING_DIRECTORY "${SCRATCH}/unrelated-cwd"
  RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
set(combined "${out}\n${err}")
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "build with a different working directory failed:\n${combined}")
endif()

set(EXPECTED "${SCRATCH}/source/hello${EXE_SUFFIX}")
if(NOT EXISTS "${EXPECTED}")
  message(FATAL_ERROR "Expected output beside the source (${EXPECTED}), got:\n${combined}")
endif()
if(NOT combined MATCHES "build: OK")
  message(FATAL_ERROR "Build did not report success: ${combined}")
endif()

# Nothing must be written into the unrelated working directory.
file(GLOB stray "${SCRATCH}/unrelated-cwd/*")
if(stray)
  message(FATAL_ERROR "Unexpected files in the working directory: ${stray}")
endif()

message(STATUS "N++ default output smoke: PASS")
