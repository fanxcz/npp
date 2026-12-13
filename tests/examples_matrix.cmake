# Builds and runs every tracked example according to tests/examples_manifest.cmake.
if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR OR NOT DEFINED MATRIX_DIR)
  message(FATAL_ERROR "NPP_BIN, NPP_SOURCE_DIR and MATRIX_DIR are required")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/examples_manifest.cmake")

file(REMOVE_RECURSE "${MATRIX_DIR}")
file(MAKE_DIRECTORY "${MATRIX_DIR}")
if(WIN32)
  set(EXE ".exe")
else()
  set(EXE "")
endif()
set(INPUT "${MATRIX_DIR}/stdin.txt")
file(WRITE "${INPUT}" "Tester\n")

set(RUN_COUNT 0)
set(GUI_COUNT 0)
set(CHECK_COUNT 0)
set(SKIP_COUNT 0)

function(build_example name backend out)
  execute_process(
    COMMAND "${NPP_BIN}" build "${NPP_SOURCE_DIR}/examples/${name}.npp"
      -o "${out}" --backend "${backend}"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out1 ERROR_VARIABLE err1 TIMEOUT 120)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "build ${name} (${backend}) failed: ${out1}\n${err1}")
  endif()
endfunction()

foreach(name IN LISTS EXAMPLE_RUN)
  set(outputs "")
  set(codes "")
  foreach(backend IN ITEMS native llvm)
    set(exe "${MATRIX_DIR}/${name}-${backend}${EXE}")
    build_example("${name}" "${backend}" "${exe}")
    execute_process(
      COMMAND "${exe}"
      WORKING_DIRECTORY "${NPP_SOURCE_DIR}"
      INPUT_FILE "${INPUT}"
      RESULT_VARIABLE rc OUTPUT_VARIABLE text ERROR_VARIABLE err TIMEOUT 10)
    if(NOT rc EQUAL 0)
      message(FATAL_ERROR "${name} (${backend}) exited ${rc}: ${err}")
    endif()
    string(REPLACE "\r\n" "\n" text "${text}")
    string(REGEX REPLACE "\n+$" "" text "${text}")
    list(APPEND outputs "${text}")
    list(APPEND codes "${rc}")
  endforeach()
  list(GET outputs 0 a)
  list(GET outputs 1 b)
  list(GET codes 0 ac)
  list(GET codes 1 bc)
  if(NOT a STREQUAL b OR NOT ac STREQUAL bc)
    message(FATAL_ERROR "${name}: backend mismatch\n--- native ---\n${a}\n--- LLVM ---\n${b}")
  endif()
  math(EXPR RUN_COUNT "${RUN_COUNT}+1")
endforeach()

foreach(name IN LISTS EXAMPLE_GUI)
  set(exe "${MATRIX_DIR}/${name}${EXE}")
  build_example("${name}" llvm "${exe}")
  execute_process(
    COMMAND "${exe}"
    WORKING_DIRECTORY "${NPP_SOURCE_DIR}"
    INPUT_FILE "${INPUT}"
    RESULT_VARIABLE rc OUTPUT_VARIABLE text ERROR_VARIABLE err TIMEOUT 5)
  if(NOT rc EQUAL 0 AND NOT "${rc}" MATCHES "timeout")
    message(FATAL_ERROR "${name} crashed: ${rc}\n${err}")
  endif()
  math(EXPR GUI_COUNT "${GUI_COUNT}+1")
endforeach()

foreach(name IN LISTS EXAMPLE_CHECK)
  execute_process(
    COMMAND "${NPP_BIN}" check "${NPP_SOURCE_DIR}/examples/${name}.npp"
    RESULT_VARIABLE rc OUTPUT_VARIABLE text ERROR_VARIABLE err TIMEOUT 60)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "${name} check failed: ${text}\n${err}")
  endif()
  math(EXPR CHECK_COUNT "${CHECK_COUNT}+1")
endforeach()

foreach(name IN LISTS EXAMPLE_TEMPLATES)
  execute_process(
    COMMAND "${NPP_BIN}" check "${NPP_SOURCE_DIR}/examples/templates/${name}.npp"
    RESULT_VARIABLE rc OUTPUT_VARIABLE text ERROR_VARIABLE err TIMEOUT 60)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "template ${name} check failed: ${text}\n${err}")
  endif()
  math(EXPR CHECK_COUNT "${CHECK_COUNT}+1")
endforeach()

foreach(name IN LISTS EXAMPLE_GL)
  build_example("${name}" llvm "${MATRIX_DIR}/${name}${EXE}")
  math(EXPR SKIP_COUNT "${SKIP_COUNT}+1")
endforeach()

set(report "${MATRIX_DIR}/examples-report.txt")
file(WRITE "${report}"
  "run: ${RUN_COUNT}\ngui: ${GUI_COUNT}\ncheck: ${CHECK_COUNT}\ngl build-only: ${SKIP_COUNT}\n")

message(STATUS "Examples matrix: ${report}")
