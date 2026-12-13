if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR)
  message(FATAL_ERROR "NPP_BIN and NPP_SOURCE_DIR are required")
endif()

set(SOURCE "${NPP_SOURCE_DIR}/tests/vm_operators.npp")
set(OUTPUTS)
set(MODES tree vm)

foreach(mode IN LISTS MODES)
  if(mode STREQUAL "tree")
    set(option "--interp=tree")
  else()
    set(option "--vm")
  endif()

  execute_process(
    COMMAND "${NPP_BIN}" run "${SOURCE}" "${option}"
    WORKING_DIRECTORY "${NPP_SOURCE_DIR}"
    RESULT_VARIABLE rc
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
    TIMEOUT 30)

  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "${mode} failed (exit ${rc}):\n${output}\n${error}")
  endif()

  string(REPLACE "\r\n" "\n" output "${output}")
  string(REGEX REPLACE "\n+$" "" output "${output}")
  list(APPEND OUTPUTS "${output}")
endforeach()

list(GET OUTPUTS 0 tree_output)
list(GET OUTPUTS 1 vm_output)
if(NOT tree_output STREQUAL vm_output)
  message(FATAL_ERROR
    "Tree interpreter and VM output differ:\n--- tree ---\n${tree_output}\n--- VM ---\n${vm_output}")
endif()

if(tree_output MATCHES "must-not-print")
  message(FATAL_ERROR "Logical operators did not short-circuit:\n${tree_output}")
endif()

message(STATUS "N++ tree/VM parity: operators, short-circuit, range/array/string iteration PASS")
