# Checks the widened JIT binary subset against the VM result.
if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR)
  message(FATAL_ERROR "NPP_BIN and NPP_SOURCE_DIR are required")
endif()

set(SRC "${NPP_SOURCE_DIR}/tests/jit_binary.npp")
set(EXPECTED "42\n-2\n42\n42\ntrue\ntrue")

execute_process(
  COMMAND "${NPP_BIN}" run "${SRC}" --vm
  RESULT_VARIABLE vm_rc OUTPUT_VARIABLE vm_out ERROR_VARIABLE vm_err TIMEOUT 30)
string(REPLACE "\r\n" "\n" vm_out "${vm_out}")
string(REGEX REPLACE "\n+$" "" vm_out "${vm_out}")
if(NOT vm_rc EQUAL 0 OR NOT vm_out STREQUAL EXPECTED)
  message(FATAL_ERROR "VM baseline failed: rc=${vm_rc}\n${vm_out}\n${vm_err}")
endif()

execute_process(
  COMMAND "${NPP_BIN}" run "${SRC}" --jit
  RESULT_VARIABLE jit_rc OUTPUT_VARIABLE jit_out ERROR_VARIABLE jit_err TIMEOUT 30)
string(REPLACE "\r\n" "\n" jit_out "${jit_out}")
string(REGEX REPLACE "\n+$" "" jit_out "${jit_out}")
if(NOT jit_rc EQUAL 0 OR NOT jit_out STREQUAL EXPECTED)
  message(FATAL_ERROR "JIT output mismatch: rc=${jit_rc}\nwant:\n${EXPECTED}\ngot:\n${jit_out}\n${jit_err}")
endif()

message(STATUS "JIT binary subset: ${EXPECTED}")
