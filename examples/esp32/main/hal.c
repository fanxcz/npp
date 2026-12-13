#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/uart.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_adc/adc_oneshot.h"

bool npp_hal_pin_output(uint64_t pin) {
    if (pin >= GPIO_NUM_MAX || !GPIO_IS_VALID_OUTPUT_GPIO((int)pin)) return false;
    return gpio_set_direction((gpio_num_t)pin, GPIO_MODE_OUTPUT) == ESP_OK;
}
bool npp_hal_pin_write(uint64_t pin, bool level) {
    if (pin >= GPIO_NUM_MAX || !GPIO_IS_VALID_OUTPUT_GPIO((int)pin)) return false;
    return gpio_set_level((gpio_num_t)pin, level) == ESP_OK;
}
bool npp_hal_pin_input(uint64_t pin) {
    if (pin >= GPIO_NUM_MAX || !GPIO_IS_VALID_GPIO((int)pin)) return false;
    return gpio_set_direction((gpio_num_t)pin, GPIO_MODE_INPUT) == ESP_OK;
}
bool npp_hal_pin_read(uint64_t pin) {
    return pin < GPIO_NUM_MAX && GPIO_IS_VALID_GPIO((int)pin) && gpio_get_level((gpio_num_t)pin);
}
uint64_t npp_hal_micros(void) { return (uint64_t)esp_timer_get_time(); }
bool npp_hal_nvs_init(void) { return nvs_flash_init() == ESP_OK; }
static bool key_for(uint64_t key, char out[16]) {
    if (key > 999999999ULL) return false;
    snprintf(out, 16, "k%lu", (unsigned long)key);
    return true;
}
bool npp_hal_store(uint64_t key, uint64_t value) {
    char name[16]; nvs_handle_t h;
    if (!key_for(key,name) || nvs_open("npp", NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t e = nvs_set_u64(h,name,value);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h); return e == ESP_OK;
}
uint64_t npp_hal_load(uint64_t key, uint64_t fallback) {
    char name[16]; nvs_handle_t h; uint64_t value;
    if (!key_for(key,name) || nvs_open("npp", NVS_READONLY, &h) != ESP_OK) return fallback;
    esp_err_t e = nvs_get_u64(h,name,&value); nvs_close(h);
    return e == ESP_OK ? value : fallback;
}
bool npp_hal_uart1_init(uint64_t tx, uint64_t rx, uint64_t baud) {
    if (tx >= GPIO_NUM_MAX || rx >= GPIO_NUM_MAX || !GPIO_IS_VALID_OUTPUT_GPIO((int)tx) || !GPIO_IS_VALID_GPIO((int)rx) || baud < 300 || baud > 2000000) return false;
    uart_config_t cfg = {.baud_rate=(int)baud,.data_bits=UART_DATA_8_BITS,.parity=UART_PARITY_DISABLE,.stop_bits=UART_STOP_BITS_1,.flow_ctrl=UART_HW_FLOWCTRL_DISABLE,.source_clk=UART_SCLK_DEFAULT};
    if (uart_param_config(UART_NUM_1,&cfg)!=ESP_OK || uart_set_pin(UART_NUM_1,(int)tx,(int)rx,UART_PIN_NO_CHANGE,UART_PIN_NO_CHANGE)!=ESP_OK) return false;
    return uart_driver_install(UART_NUM_1,256,0,0,NULL,0)==ESP_OK;
}
bool npp_hal_uart1_write(uint64_t value) {
    if (value > 255) return false;
    uint8_t b=(uint8_t)value; return uart_write_bytes(UART_NUM_1,&b,1)==1;
}
uint64_t npp_hal_uart1_read(void) {
    uint8_t b; return uart_read_bytes(UART_NUM_1,&b,1,0)==1 ? b : 256;
}
bool npp_hal_pwm_start(uint64_t pin, uint64_t hz, uint64_t duty) {
    if (pin >= GPIO_NUM_MAX || !GPIO_IS_VALID_OUTPUT_GPIO((int)pin) || hz < 10 || hz > 20000 || duty > 1023) return false;
    ledc_timer_config_t timer={.speed_mode=LEDC_LOW_SPEED_MODE,.duty_resolution=LEDC_TIMER_10_BIT,.timer_num=LEDC_TIMER_0,.freq_hz=(uint32_t)hz,.clk_cfg=LEDC_AUTO_CLK};
    if (ledc_timer_config(&timer)!=ESP_OK) return false;
    ledc_channel_config_t channel={.gpio_num=(int)pin,.speed_mode=LEDC_LOW_SPEED_MODE,.channel=LEDC_CHANNEL_0,.timer_sel=LEDC_TIMER_0,.duty=(uint32_t)duty};
    return ledc_channel_config(&channel)==ESP_OK;
}
uint64_t npp_hal_adc_read(uint64_t channel) {
    // ADC1 has at most ten channels on the supported ESP32 families.
    // The driver validates the target-specific channel before reading.
    if (channel >= 10) return UINT64_MAX;
    adc_oneshot_unit_handle_t h;
    adc_oneshot_unit_init_cfg_t init={.unit_id=ADC_UNIT_1};
    if (adc_oneshot_new_unit(&init,&h)!=ESP_OK) return UINT64_MAX;
    adc_oneshot_chan_cfg_t cfg={.atten=ADC_ATTEN_DB_12,.bitwidth=ADC_BITWIDTH_DEFAULT};
    int value=0;
    esp_err_t e=adc_oneshot_config_channel(h,(adc_channel_t)channel,&cfg);
    if(e==ESP_OK) e=adc_oneshot_read(h,(adc_channel_t)channel,&value);
    adc_oneshot_del_unit(h);
    return e==ESP_OK ? (uint64_t)value : UINT64_MAX;
}
bool npp_hal_wifi_start(void) {
    if (esp_netif_init()!=ESP_OK || esp_event_loop_create_default()!=ESP_OK) return false;
    if (!esp_netif_create_default_wifi_sta()) return false;
    wifi_init_config_t cfg=WIFI_INIT_CONFIG_DEFAULT();
    return esp_wifi_init(&cfg)==ESP_OK && esp_wifi_set_mode(WIFI_MODE_STA)==ESP_OK && esp_wifi_start()==ESP_OK;
}
