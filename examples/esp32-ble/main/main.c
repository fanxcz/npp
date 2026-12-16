#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include "esp_random.h"
#include "bootloader_random.h"
bool npp_fw_ble_mailbox_start(uint8_t*, uint64_t);
void npp_fw_run(void);
void npp_hal_demo_received(int64_t count) {
    printf("Received %lld bytes\n", (long long)count);
}
void app_main(void) {
    uint8_t token[16];
    bootloader_random_enable();
    esp_fill_random(token, sizeof(token));
    bootloader_random_disable();
    printf("Private test token: ");
    for (unsigned i = 0; i < sizeof(token); ++i)
        printf("%02x", (unsigned)token[i]);
    printf("\n");
    if (npp_fw_ble_mailbox_start(token, sizeof(token)))
        npp_fw_run();
}
