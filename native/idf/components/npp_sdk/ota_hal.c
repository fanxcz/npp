/* Single-application-task OTA session; the current running slot is never erased. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "esp_ota_ops.h"
#include "mbedtls/sha256.h"

static const esp_partition_t* target;
static esp_ota_handle_t handle;
static mbedtls_sha256_context sha;
static uint8_t expected[32];
static uint64_t size, written;
static bool active, verified;

void npp_hal_sdk_ota_abort(void) {
    if (active) {
        esp_ota_abort(handle);
        mbedtls_sha256_free(&sha);
    }
    active = false;
    verified = false;
    target = NULL;
    written = 0;
    size = 0;
    memset(expected, 0, sizeof(expected));
}

bool npp_hal_sdk_ota_begin(uint64_t image_size, uint8_t* digest, uint64_t digest_length) {
    if (active || verified || !digest || digest_length != 32 || image_size == 0)
        return false;
    const esp_partition_t* next = esp_ota_get_next_update_partition(NULL);
    const esp_partition_t* running = esp_ota_get_running_partition();
    if (!next || !running || next->address == running->address || image_size > next->size)
        return false;
    if (esp_ota_begin(next, (size_t)image_size, &handle) != ESP_OK)
        return false;
    mbedtls_sha256_init(&sha);
    if (mbedtls_sha256_starts(&sha, 0) != 0) {
        esp_ota_abort(handle);
        mbedtls_sha256_free(&sha);
        return false;
    }
    target = next;
    memcpy(expected, digest, 32);
    size = image_size;
    written = 0;
    active = true;
    return true;
}

bool npp_hal_sdk_ota_write(uint8_t* data, uint64_t length) {
    if (!active || !data || length == 0 || length > 4096 || length > size - written)
        return false;
    if (esp_ota_write(handle, data, (size_t)length) != ESP_OK ||
        mbedtls_sha256_update(&sha, data, (size_t)length) != 0) {
        npp_hal_sdk_ota_abort();
        return false;
    }
    written += length;
    return true;
}

bool npp_hal_sdk_ota_finish(void) {
    if (!active || written != size)
        return false;
    uint8_t digest[32];
    int status = mbedtls_sha256_finish(&sha, digest);
    unsigned difference = 0;
    if (status == 0) {
        for (unsigned i = 0; i < 32; ++i)
            difference |= digest[i] ^ expected[i];
    }
    if (status != 0 || difference != 0) {
        npp_hal_sdk_ota_abort();
        return false;
    }
    esp_err_t result = esp_ota_end(handle);
    mbedtls_sha256_free(&sha);
    active = false;
    verified = result == ESP_OK;
    if (!verified)
        target = NULL;
    memset(expected, 0, sizeof(expected));
    return verified;
}

bool npp_hal_sdk_ota_activate(void) {
    if (!verified || !target)
        return false;
    if (esp_ota_set_boot_partition(target) != ESP_OK)
        return false;
    npp_hal_sdk_ota_abort();
    return true;
}
