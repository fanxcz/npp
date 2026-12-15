idf_component_register(SRCS sdk_hal.c ota_hal.c
    PRIV_REQUIRES esp_driver_gpio esp_hw_support spi_flash heap app_update esp_system esp_timer esp_wifi nvs_flash mbedtls freertos)
