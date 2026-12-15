if(NOT DEFINED ENV{NPP_COMPILER})
    message(FATAL_ERROR "Set NPP_COMPILER to the absolute path to the host npp executable.")
endif()
set(NPP_COMPILER "$ENV{NPP_COMPILER}")
set(NPP_SOURCE "${CMAKE_CURRENT_LIST_DIR}/blink.npp" CACHE FILEPATH "N++ firmware source")
get_filename_component(npp_source "${NPP_SOURCE}" ABSOLUTE)
set(generated "${CMAKE_CURRENT_BINARY_DIR}/firmware.c")
idf_component_register(SRCS main.c hal.c "${generated}" PRIV_REQUIRES esp_driver_gpio esp_driver_uart esp_driver_ledc esp_timer nvs_flash esp_wifi esp_event esp_netif esp_adc npp_sdk)
file(GLOB sdk_modules CONFIGURE_DEPENDS "${NPP_IDF_SDK}/stdlib/*.npp")
add_custom_command(
    OUTPUT "${generated}"
    COMMAND "${CMAKE_COMMAND}" "-DNPP_COMPILER=${NPP_COMPILER}" "-DINPUT=${npp_source}"
            "-DOUTPUT=${generated}" "-DNPP_STD_DIR=${NPP_IDF_SDK}/stdlib" -P "${CMAKE_CURRENT_LIST_DIR}/emit.cmake"
    DEPENDS "${npp_source}" ${sdk_modules} "${NPP_COMPILER}" "${CMAKE_CURRENT_LIST_DIR}/emit.cmake"
    VERBATIM)
