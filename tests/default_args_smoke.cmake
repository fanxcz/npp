# Default argument values must work in the native subset, LLVM codegen and
# the runtime interpreter/VM.
if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR)
  message(FATAL_ERROR "NPP_BIN and NPP_SOURCE_DIR are required")
endif()

set(SOURCE "${NPP_SOURCE_DIR}/tests/default_args_smoke.npp")
set(SCRATCH "${CMAKE_BINARY_DIR}/default-args-smoke")
file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}")

execute_process(
  COMMAND "${NPP_BIN}" check "${SOURCE}" --backend native
  RESULT_VARIABLE native_rc
  OUTPUT_VARIABLE native_out
  ERROR_VARIABLE native_err
)
if(NOT native_rc EQUAL 0)
  message(FATAL_ERROR "native check failed:\n${native_out}\n${native_err}")
endif()

execute_process(
  COMMAND "${NPP_BIN}" check "${SOURCE}" --backend llvm
  RESULT_VARIABLE llvm_rc
  OUTPUT_VARIABLE llvm_out
  ERROR_VARIABLE llvm_err
)
if(NOT llvm_rc EQUAL 0)
  message(FATAL_ERROR "LLVM check failed:\n${llvm_out}\n${llvm_err}")
endif()

execute_process(
  COMMAND "${NPP_BIN}" run "${SOURCE}"
  RESULT_VARIABLE run_rc
  OUTPUT_VARIABLE run_out
  ERROR_VARIABLE run_err
  TIMEOUT 30
)
if(NOT run_rc EQUAL 0)
  message(FATAL_ERROR "interpreter run failed:\n${run_out}\n${run_err}")
endif()
string(REPLACE "\r\n" "\n" run_out "${run_out}")
if(NOT run_out MATCHES "N\\+\\+ default arguments: PASS")
  message(FATAL_ERROR "unexpected interpreter output: [${run_out}]")
endif()

execute_process(
  COMMAND "${NPP_BIN}" run "${SOURCE}" --vm
  RESULT_VARIABLE vm_rc
  OUTPUT_VARIABLE vm_out
  ERROR_VARIABLE vm_err
  TIMEOUT 30
)
if(NOT vm_rc EQUAL 0)
  message(FATAL_ERROR "VM run failed:\n${vm_out}\n${vm_err}")
endif()
if(NOT vm_out MATCHES "N\\+\\+ default arguments: PASS")
  message(FATAL_ERROR "unexpected VM output: [${vm_out}]")
endif()

message(STATUS "N++ default arguments: PASS")
