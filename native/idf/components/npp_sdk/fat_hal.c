/* Wear-levelled FAT storage. Operate from one task and never auto-format. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include "esp_vfs_fat.h"
#include "wear_levelling.h"

#define ROOT "/nppfat"
static wl_handle_t volume = WL_INVALID_HANDLE;

bool npp_hal_sdk_fat_mount(void) {
    if (volume != WL_INVALID_HANDLE)
        return true;
    const esp_vfs_fat_mount_config_t config = {
        .format_if_mount_failed = false,
        .max_files = 2,
        .allocation_unit_size = 4096,
    };
    wl_handle_t handle = WL_INVALID_HANDLE;
    if (esp_vfs_fat_spiflash_mount_rw_wl(ROOT, "nppfat", &config, &handle) != ESP_OK)
        return false;
    volume = handle;
    return true;
}

bool npp_hal_sdk_fat_unmount(void) {
    if (volume == WL_INVALID_HANDLE)
        return false;
    if (esp_vfs_fat_spiflash_unmount_rw_wl(ROOT, volume) != ESP_OK)
        return false;
    volume = WL_INVALID_HANDLE;
    return true;
}

// Restrict to a single ASCII 8.3 file name; no paths, traversal or directories.
static bool file_path(uint8_t* name, uint64_t len, char path[32]) {
    if (volume == WL_INVALID_HANDLE || !name || !len || len > 12)
        return false;
    unsigned base = 0, ext = 0;
    bool dot = false;
    for (uint64_t i = 0; i < len; ++i) {
        uint8_t c = name[i];
        if (c == '.') {
            if (dot || !base)
                return false;
            dot = true;
        } else {
            if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                  c == '_' || c == '-'))
                return false;
            if (dot) {
                if (++ext > 3)
                    return false;
            } else if (++base > 8)
                return false;
        }
    }
    if (!base || (dot && !ext))
        return false;
    memcpy(path, ROOT "/", sizeof(ROOT "/") - 1);
    memcpy(path + sizeof(ROOT "/") - 1, name, (size_t)len);
    path[sizeof(ROOT "/") - 1 + len] = 0;
    return true;
}

int64_t npp_hal_sdk_fat_read(
    uint8_t* name, uint64_t name_len, uint64_t offset, uint8_t* data, uint64_t length) {
    char path[32];
    if (!data || !length || length > 4096 || offset > 4194304 || !file_path(name, name_len, path))
        return -1;
    FILE* f = fopen(path, "rb");
    if (!f)
        return -1;
    int64_t result = -1;
    if (fseek(f, (long)offset, SEEK_SET) == 0) {
        size_t count = fread(data, 1, (size_t)length, f);
        if (!ferror(f))
            result = (int64_t)count;
    }
    if (fclose(f) != 0)
        return -1;
    return result;
}

int64_t npp_hal_sdk_fat_write(
    uint8_t* name, uint64_t name_len, uint64_t offset, uint8_t* data, uint64_t length) {
    char path[32];
    if (!data || !length || length > 4096 || offset > 4194304 || length > 4194304 - offset ||
        !file_path(name, name_len, path))
        return -1;
    FILE* f = fopen(path, "r+b");
    if (!f && errno == ENOENT && offset == 0)
        f = fopen(path, "wb");
    if (!f)
        return -1;
    int64_t result = -1;
    if (fseek(f, 0, SEEK_END) == 0) {
        long end = ftell(f);
        if (end >= 0 && offset <= (uint64_t)end && fseek(f, (long)offset, SEEK_SET) == 0) {
            size_t count = fwrite(data, 1, (size_t)length, f);
            if (!ferror(f) && fflush(f) == 0)
                result = (int64_t)count;
        }
    }
    if (fclose(f) != 0)
        return -1;
    return result;
}

bool npp_hal_sdk_fat_remove(uint8_t* name, uint64_t name_len) {
    char path[32];
    return file_path(name, name_len, path) && remove(path) == 0;
}
