#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

void npp_fw_run(void);

void npp_hal_ready(void) {
    ESP_LOGI("npp", "N++ firmware ready");
}

void npp_hal_gpio(bool level) {
    if (CONFIG_NPP_DEMO_GPIO >= 0) {
        ESP_ERROR_CHECK(gpio_set_level(CONFIG_NPP_DEMO_GPIO, level));
    }
}

void npp_hal_delay_ms(uint64_t milliseconds) {
    // Limit each sleep to one second to avoid overflowing the tick conversion.
    do {
        const uint32_t chunk_ms = milliseconds > 1000 ? 1000 : (uint32_t)milliseconds;
        const TickType_t ticks = pdMS_TO_TICKS(chunk_ms);
        vTaskDelay(ticks ? ticks : 1);
        milliseconds -= chunk_ms;
    } while (milliseconds != 0);
}

void app_main(void) {
    if (CONFIG_NPP_DEMO_GPIO >= 0) {
        ESP_ERROR_CHECK(gpio_reset_pin(CONFIG_NPP_DEMO_GPIO));
        ESP_ERROR_CHECK(gpio_set_direction(CONFIG_NPP_DEMO_GPIO, GPIO_MODE_OUTPUT));
    }
    npp_fw_run();
}
