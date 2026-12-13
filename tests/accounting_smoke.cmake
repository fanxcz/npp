# End-to-end check for the accounting library across execution modes.
if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR)
  message(FATAL_ERROR "NPP_BIN and NPP_SOURCE_DIR are required")
endif()

set(SRC "${NPP_SOURCE_DIR}/tests/accounting_smoke.npp")
set(WANT "1234,56\n2\nSales\n2026-01\n2\ntrue\n2\n50 Cash 100,00 0,00 100,00\n10000\n120,00\n1100,00\n92,50\nUSD,9250")

function(check_mode name)
  execute_process(
    COMMAND "${NPP_BIN}" run "${SRC}" ${ARGN}
    RESULT_VARIABLE rc OUTPUT_VARIABLE text ERROR_VARIABLE err TIMEOUT 60)
  string(REPLACE "\r\n" "\n" text "${text}")
  string(REGEX REPLACE "\n+$" "" text "${text}")
  if(NOT rc EQUAL 0 OR NOT text STREQUAL WANT)
    message(FATAL_ERROR "${name} mismatch: rc=${rc}\n--- want ---\n${WANT}\n--- got ---\n${text}\n${err}")
  endif()
  message(STATUS "accounting ${name}: PASS")
endfunction()

check_mode(vm --vm)
check_mode(tree --interp=tree)

# Compiled backends must agree with the interpreted contract. The builtin
# native backend has no emitter on macOS, so that matrix entry is skipped
# there just like in the other native smoke tests.
set(COMPILED_MODES llvm)
if(NOT APPLE)
  list(INSERT COMPILED_MODES 0 native)
endif()
foreach(mode ${COMPILED_MODES})
  set(exe "${CMAKE_CURRENT_BINARY_DIR}/accounting-${mode}")
  if(WIN32)
    set(exe "${exe}.exe")
  endif()
  execute_process(
    COMMAND "${NPP_BIN}" build "${SRC}" -o "${exe}" --backend ${mode}
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 120)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "${mode} build failed:\n${out}\n${err}")
  endif()
  execute_process(
    COMMAND "${exe}"
    RESULT_VARIABLE rc OUTPUT_VARIABLE text ERROR_VARIABLE err TIMEOUT 30)
  string(REPLACE "\r\n" "\n" text "${text}")
  string(REGEX REPLACE "\n+$" "" text "${text}")
  if(NOT rc EQUAL 0 OR NOT text STREQUAL WANT)
    message(FATAL_ERROR "${mode} mismatch: rc=${rc}\n--- want ---\n${WANT}\n--- got ---\n${text}\n${err}")
  endif()
  message(STATUS "accounting ${mode}: PASS")
endforeach()
