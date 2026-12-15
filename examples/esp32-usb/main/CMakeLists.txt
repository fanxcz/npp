if(NOT DEFINED ENV{NPP_COMPILER})
    message(FATAL_ERROR "Set NPP_COMPILER to the host npp executable")
endif()
set(source "${CMAKE_CURRENT_LIST_DIR}/main.npp")
set(generated "${CMAKE_CURRENT_BINARY_DIR}/firmware.c")
file(GLOB sdk_modules CONFIGURE_DEPENDS "${NPP_IDF_SDK}/stdlib/*.npp")
idf_component_register(SRCS main.c "${generated}" PRIV_REQUIRES npp_sdk npp_sdk_usb)
add_custom_command(OUTPUT "${generated}"
    COMMAND "${CMAKE_COMMAND}" "-DNPP_COMPILER=$ENV{NPP_COMPILER}" "-DINPUT=${source}"
        "-DOUTPUT=${generated}" "-DNPP_STD_DIR=${NPP_IDF_SDK}/stdlib"
        -P "${CMAKE_CURRENT_LIST_DIR}/../../esp32/main/emit.cmake"
    DEPENDS "${source}" ${sdk_modules} "$ENV{NPP_COMPILER}"
        "${CMAKE_CURRENT_LIST_DIR}/../../esp32/main/emit.cmake"
    VERBATIM)
