#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include "esp_random.h"
#include "bootloader_random.h"
bool npp_fw_wifi_ap_start(uint8_t*, uint64_t, uint8_t*, uint64_t, uint64_t);
bool npp_fw_http_server_start(uint8_t*, uint64_t);
static void random_hex(uint8_t* out, unsigned count) {
    const char digits[] = "0123456789abcdef";
    uint8_t raw[16];
    esp_fill_random(raw, count / 2);
    for (unsigned i = 0; i < count / 2; ++i) {
        out[2 * i] = digits[raw[i] >> 4];
        out[2 * i + 1] = digits[raw[i] & 15];
    }
}
void app_main(void) {
    uint8_t ssid[] = "Npp-HTTP-demo", pass[17] = {0}, token[33] = {0};
    bootloader_random_enable();
    random_hex(pass, 16);
    random_hex(token, 32);
    bootloader_random_disable();
    if (!npp_fw_wifi_ap_start(ssid, sizeof(ssid) - 1, pass, 16, 1))
        return;
    if (!npp_fw_http_server_start(token, 32))
        return;
    printf("Private test AP: %s password: %s\nX-Npp-Token: %s\n",
           (char*)ssid,
           (char*)pass,
           (char*)token);
}
