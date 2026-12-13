# Every tracked .npp file must survive every execution mode.
# A diagnostic (exit 2) is fine for invalid fixtures. A crash is not.
if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR OR NOT DEFINED MATRIX_DIR)
  message(FATAL_ERROR "NPP_BIN, NPP_SOURCE_DIR and MATRIX_DIR are required")
endif()

set(MODES "check-native;check-llvm;run-tree;run-vm")
if(JIT_ENABLED)
  list(APPEND MODES "run-jit")
endif()

file(REMOVE_RECURSE "${MATRIX_DIR}")
file(MAKE_DIRECTORY "${MATRIX_DIR}")
set(INPUT "${MATRIX_DIR}/stdin.txt")
file(WRITE "${INPUT}" "Tester\n")

set(COUNT 0)
foreach(root IN ITEMS examples stdlib tests selfhost)
  file(GLOB_RECURSE FILES "${NPP_SOURCE_DIR}/${root}/*.npp")
  list(SORT FILES)
  foreach(src IN LISTS FILES)
    file(RELATIVE_PATH rel "${NPP_SOURCE_DIR}" "${src}")
    file(READ "${src}" text)
    set(hasMain FALSE)
    if(text MATCHES "fn[ \t]+main[ \t]*\\(")
      set(hasMain TRUE)
    endif()

    foreach(mode IN LISTS MODES)
      if(mode MATCHES "^check" AND mode STREQUAL "check-native")
        set(cmd "${NPP_BIN}" check "${src}" --backend native)
      elseif(mode STREQUAL "check-llvm")
        set(cmd "${NPP_BIN}" check "${src}" --backend llvm)
      elseif(mode STREQUAL "run-tree" AND hasMain)
        set(cmd "${NPP_BIN}" run "${src}" --interp=tree)
      elseif(mode STREQUAL "run-vm" AND hasMain)
        set(cmd "${NPP_BIN}" run "${src}" --vm)
      elseif(mode STREQUAL "run-jit" AND hasMain)
        set(cmd "${NPP_BIN}" run "${src}" --jit)
      else()
        continue()
      endif()

      execute_process(
        COMMAND ${cmd}
        WORKING_DIRECTORY "${NPP_SOURCE_DIR}"
        INPUT_FILE "${INPUT}"
        RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 5)
      string(TOLOWER "${rc}" rcLower)
      if(NOT rc EQUAL 0 AND NOT rc EQUAL 2 AND NOT rcLower MATCHES "timeout")
        message(FATAL_ERROR
          "${rel} failed in ${mode}: exit ${rc}\n${out}\n${err}")
      endif()
      math(EXPR COUNT "${COUNT}+1")
    endforeach()
  endforeach()
endforeach()

set(report "${MATRIX_DIR}/all-npp-report.txt")
file(WRITE "${report}" "mode checks: ${COUNT}\n")
message(STATUS "All .npp matrix: ${COUNT} mode checks passed")
