idf_component_register(SRCS usb_hal.c PRIV_REQUIRES esp_hw_support esp_tinyusb tinyusb esp_partition)

if(NPP_USB_FEATURE_CHANNEL)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE NPP_USB_FEATURE_CHANNEL=1)
endif()

if(NPP_USB_READONLY_MSC)
    target_sources(${COMPONENT_LIB} PRIVATE msc_readonly.c)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE NPP_USB_READONLY_MSC=1)
else()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE NPP_USB_READONLY_MSC=0)
endif()
