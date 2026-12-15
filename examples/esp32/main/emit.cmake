execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "NPP_STD_DIR=${NPP_STD_DIR}" "${NPP_COMPILER}" emit-embedded-c "${INPUT}"
    OUTPUT_VARIABLE generated
    RESULT_VARIABLE status)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "N++ code generation failed for ${INPUT}")
endif()
file(WRITE "${OUTPUT}" "${generated}")
