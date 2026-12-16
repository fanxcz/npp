/* Read-only raw FAT export. No wear levelling, VFS mount, or flash writes. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "esp_partition.h"
#include "class/msc/msc_device.h"

enum { BLOCK = 512 };
static const esp_partition_t* disk;
static bool ejected;

bool npp_hal_sdk_msc_init(void) {
    disk = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, "nppdisk");
    uint8_t boot[BLOCK];
    if (!disk || disk->size < BLOCK || disk->size % BLOCK ||
        esp_partition_read(disk, 0, boot, sizeof(boot)) != ESP_OK || boot[510] != 0x55 ||
        boot[511] != 0xaa || ((uint16_t)boot[11] | ((uint16_t)boot[12] << 8)) != BLOCK) {
        disk = NULL;
        return false;
    }
    ejected = false;
    return true;
}

bool npp_hal_sdk_msc_ready(void) {
    return disk != NULL && !ejected;
}
uint64_t npp_hal_sdk_msc_bytes(void) {
    return disk ? disk->size : 0;
}

void tud_msc_inquiry_cb(uint8_t lun, uint8_t vendor[8], uint8_t product[16], uint8_t revision[4]) {
    (void)lun;
    memcpy(vendor, "N++     ", 8);
    memcpy(product, "Pult Read Only  ", 16);
    memcpy(revision, "6.00", 4);
}

bool tud_msc_test_unit_ready_cb(uint8_t lun) {
    if (lun || !npp_hal_sdk_msc_ready()) {
        tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, 0x3a, 0);
        return false;
    }
    return true;
}

void tud_msc_capacity_cb(uint8_t lun, uint32_t* count, uint16_t* size) {
    *count = lun || !disk ? 0 : disk->size / BLOCK;
    *size = BLOCK;
}

bool tud_msc_is_writable_cb(uint8_t lun) {
    (void)lun;
    return false;
}

bool tud_msc_start_stop_cb(uint8_t lun, uint8_t power, bool start, bool load_eject) {
    (void)power;
    if (lun || !disk)
        return false;
    if (load_eject)
        ejected = !start;
    return true;
}

int32_t tud_msc_read10_cb(uint8_t lun, uint32_t lba, uint32_t offset, void* buffer, uint32_t size) {
    uint64_t address = (uint64_t)lba * BLOCK + offset;
    if (lun || !npp_hal_sdk_msc_ready() || offset >= BLOCK || address > disk->size ||
        size > disk->size - address ||
        esp_partition_read(disk, (size_t)address, buffer, size) != ESP_OK) {
        tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x21, 0);
        return -1;
    }
    return (int32_t)size;
}

int32_t
tud_msc_write10_cb(uint8_t lun, uint32_t lba, uint32_t offset, uint8_t* buffer, uint32_t size) {
    (void)lba;
    (void)offset;
    (void)buffer;
    (void)size;
    tud_msc_set_sense(lun, SCSI_SENSE_DATA_PROTECT, 0x27, 0);
    return -1;
}

int32_t tud_msc_scsi_cb(uint8_t lun, const uint8_t command[16], void* buffer, uint16_t size) {
    (void)buffer;
    (void)size;
    if (command[0] == 0x35 && !lun)
        return 0; /* synchronize cache: no writes */
    tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x20, 0);
    return -1;
}
