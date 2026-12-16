/* ESP-IDF 5.5 SDK adapter. No Arduino, no desktop runtime. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "driver/gpio.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/sha256.h"
#include "nvs.h"
#include "nvs_flash.h"

uint64_t npp_hal_sdk_chip_info(uint64_t field) {
    esp_chip_info_t info;
    esp_chip_info(&info);
    switch (field) {
    case 0:
        return info.model;
    case 1:
        return info.cores;
    case 2:
        return info.revision;
    default:
        return 0;
    }
}

uint64_t npp_hal_sdk_micros(void) {
    return (uint64_t)esp_timer_get_time();
}

bool npp_hal_sdk_gpio_mode(uint64_t pin, bool output) {
    if (pin >= GPIO_NUM_MAX || !GPIO_IS_VALID_GPIO((int)pin))
        return false;
    if (output && !GPIO_IS_VALID_OUTPUT_GPIO((int)pin))
        return false;
    return gpio_set_direction((gpio_num_t)pin, output ? GPIO_MODE_OUTPUT : GPIO_MODE_INPUT) ==
           ESP_OK;
}

bool npp_hal_sdk_gpio_write(uint64_t pin, bool high) {
    if (pin >= GPIO_NUM_MAX || !GPIO_IS_VALID_OUTPUT_GPIO((int)pin))
        return false;
    return gpio_set_level((gpio_num_t)pin, high) == ESP_OK;
}

uint64_t npp_hal_sdk_gpio_read(uint64_t pin) {
    if (pin >= GPIO_NUM_MAX || !GPIO_IS_VALID_GPIO((int)pin))
        return 2;
    return gpio_get_level((gpio_num_t)pin) ? 1 : 0;
}

bool npp_hal_sdk_wifi_connected(void) {
    wifi_ap_record_t info;
    return esp_wifi_sta_get_ap_info(&info) == ESP_OK;
}

int64_t npp_hal_sdk_wifi_rssi(void) {
    wifi_ap_record_t info;
    return esp_wifi_sta_get_ap_info(&info) == ESP_OK ? info.rssi : -128;
}

uint64_t npp_hal_sdk_flash_size(void) {
    uint32_t size = 0;
    return esp_flash_get_size(NULL, &size) == ESP_OK ? size : 0;
}

bool npp_hal_sdk_nvs_init(void) {
    return nvs_flash_init() == ESP_OK;
}

static bool sdk_key(uint64_t key, char name[16]) {
    if (key > 999999999ULL)
        return false;
    snprintf(name, 16, "k%lu", (unsigned long)key);
    return true;
}

bool npp_hal_sdk_nvs_set(uint64_t key, uint64_t value) {
    char name[16];
    nvs_handle_t handle;
    if (!sdk_key(key, name) || nvs_open("npp_sdk", NVS_READWRITE, &handle) != ESP_OK)
        return false;
    esp_err_t status = nvs_set_u64(handle, name, value);
    if (status == ESP_OK)
        status = nvs_commit(handle);
    nvs_close(handle);
    return status == ESP_OK;
}

bool npp_hal_sdk_nvs_get(uint64_t key, uint64_t* out) {
    char name[16];
    nvs_handle_t handle;
    if (!out || !sdk_key(key, name) || nvs_open("npp_sdk", NVS_READONLY, &handle) != ESP_OK)
        return false;
    esp_err_t status = nvs_get_u64(handle, name, out);
    nvs_close(handle);
    return status == ESP_OK;
}

uint64_t npp_hal_sdk_psram(uint64_t field) {
    switch (field) {
    case 0:
        return heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    case 1:
        return heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    case 2:
        return heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
    default:
        return 0;
    }
}

bool npp_hal_sdk_sha256(uint8_t* input, uint64_t length, uint8_t* output) {
    if (!input || !output || length > 4096)
        return false;
    return mbedtls_sha256(input, (size_t)length, output, 0) == 0;
}

uint64_t npp_hal_sdk_ota_capacity(void) {
    const esp_partition_t* partition = esp_ota_get_next_update_partition(NULL);
    return partition ? partition->size : 0;
}

void npp_hal_sdk_sleep(uint64_t milliseconds) {
    do {
        uint32_t chunk = milliseconds > 1000 ? 1000 : (uint32_t)milliseconds;
        TickType_t ticks = pdMS_TO_TICKS(chunk);
        vTaskDelay(ticks ? ticks : 1);
        milliseconds -= chunk;
    } while (milliseconds);
}

uint64_t npp_hal_sdk_task_count(void) {
    return uxTaskGetNumberOfTasks();
}

static portMUX_TYPE irq_lock = portMUX_INITIALIZER_UNLOCKED;
static uint32_t irq_count[GPIO_NUM_MAX];
static bool irq_attached[GPIO_NUM_MAX];

static void sdk_irq(void* argument) {
    unsigned pin = (unsigned)(uintptr_t)argument;
    portENTER_CRITICAL_ISR(&irq_lock);
    if (irq_count[pin] != UINT32_MAX)
        ++irq_count[pin];
    portEXIT_CRITICAL_ISR(&irq_lock);
}

// Attachment/detachment must be serialized by the application task.
bool npp_hal_sdk_irq_attach(uint64_t pin) {
    if (pin >= GPIO_NUM_MAX || !GPIO_IS_VALID_GPIO((int)pin) || irq_attached[pin])
        return false;
    esp_err_t status = gpio_install_isr_service(0);
    if (status != ESP_OK && status != ESP_ERR_INVALID_STATE)
        return false;
    if (gpio_set_intr_type((gpio_num_t)pin, GPIO_INTR_POSEDGE) != ESP_OK)
        return false;
    portENTER_CRITICAL(&irq_lock);
    irq_count[pin] = 0;
    portEXIT_CRITICAL(&irq_lock);
    if (gpio_isr_handler_add((gpio_num_t)pin, sdk_irq, (void*)(uintptr_t)pin) != ESP_OK)
        return false;
    irq_attached[pin] = true;
    return true;
}

bool npp_hal_sdk_irq_detach(uint64_t pin) {
    if (pin >= GPIO_NUM_MAX || !irq_attached[pin])
        return false;
    if (gpio_isr_handler_remove((gpio_num_t)pin) != ESP_OK)
        return false;
    irq_attached[pin] = false;
    return true;
}

uint64_t npp_hal_sdk_irq_take(uint64_t pin) {
    if (pin >= GPIO_NUM_MAX || !irq_attached[pin])
        return UINT64_MAX;
    portENTER_CRITICAL(&irq_lock);
    uint32_t count = irq_count[pin];
    irq_count[pin] = 0;
    portEXIT_CRITICAL(&irq_lock);
    return count;
}

bool npp_hal_sdk_watchdog_add(void) {
    return esp_task_wdt_add(NULL) == ESP_OK;
}
bool npp_hal_sdk_watchdog_feed(void) {
    return esp_task_wdt_reset() == ESP_OK;
}
bool npp_hal_sdk_watchdog_remove(void) {
    return esp_task_wdt_delete(NULL) == ESP_OK;
}
