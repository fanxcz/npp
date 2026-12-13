if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR)
    message(FATAL_ERROR "NPP_BIN and NPP_SOURCE_DIR are required")
endif()

set(SOURCE "${NPP_SOURCE_DIR}/tests/regression_programs/backend_option.npp")
set(SCRATCH "${CMAKE_BINARY_DIR}/backend-option-smoke")
file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}")

foreach(MODE IN ITEMS "run" "direct")
    set(OUTPUT "${SCRATCH}/backend-option-${MODE}")
    if(MODE STREQUAL "run")
        execute_process(
            COMMAND "${NPP_BIN}" run "${SOURCE}" --backend llvm -o "${OUTPUT}"
            RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 45)
    else()
        execute_process(
            COMMAND "${NPP_BIN}" "${SOURCE}" --backend llvm -o "${OUTPUT}"
            RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 45)
    endif()

    if(NOT rc EQUAL 0 OR NOT out MATCHES "backend option: PASS")
        message(FATAL_ERROR
            "${MODE} launch did not use the requested LLVM backend (exit ${rc}):\n${out}\n${err}")
    endif()
    message(STATUS "PASS ${MODE} launch honours --backend llvm")
endforeach()

message(STATUS "N++ backend selection smoke test: PASS")
