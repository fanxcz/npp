/* Optional TinyUSB HID transport for ESP32-S2/S3.
 * Call from one application task. The SDK does not claim simultaneous
 * native USB Serial/JTAG operation on a board with one internal USB PHY.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "esp_mac.h"
#include "tinyusb.h"
#include "class/hid/hid_device.h"
#if NPP_USB_READONLY_MSC
#include "class/msc/msc_device.h"
bool npp_hal_sdk_msc_init(void);
#endif

static const uint8_t reports[] = {
    TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(1)),
    TUD_HID_REPORT_DESC_MOUSE(HID_REPORT_ID(2)),
#if NPP_USB_MEDIA
    TUD_HID_REPORT_DESC_CONSUMER(HID_REPORT_ID(5)),
#endif
    /* Gamepad report: X, Y, Rx, Ry, then 16 buttons. No hat or triggers. */
    0x05,
    0x01,
    0x09,
    0x05,
    0xa1,
    0x01,
    0x85,
    0x03,
    0x09,
    0x30,
    0x09,
    0x31,
    0x09,
    0x33,
    0x09,
    0x34,
    0x15,
    0x81,
    0x25,
    0x7f,
    0x75,
    0x08,
    0x95,
    0x04,
    0x81,
    0x02,
    0x05,
    0x09,
    0x19,
    0x01,
    0x29,
    0x10,
    0x15,
    0x00,
    0x25,
    0x01,
    0x75,
    0x01,
    0x95,
    0x10,
    0x81,
    0x02,
    0xc0,
#if NPP_USB_FEATURE_CHANNEL
    // Vendor page 0xff42, usage 1. Report ID 4 + 15 data bytes on EP0.
    HID_USAGE_PAGE_N(0xff42, 2),
    HID_USAGE(1),
    HID_COLLECTION(HID_COLLECTION_APPLICATION),
    HID_REPORT_ID(4) HID_USAGE(2),
    HID_LOGICAL_MIN(0),
    HID_LOGICAL_MAX_N(255, 2),
    HID_REPORT_SIZE(8),
    HID_REPORT_COUNT(15),
    HID_FEATURE(HID_DATA | HID_VARIABLE | HID_ABSOLUTE),
    HID_COLLECTION_END,
#endif
};

#if NPP_USB_FEATURE_CHANNEL
// Application hooks execute in the TinyUSB task and must not block.
void npp_usb_feature_read(uint8_t data[15]);
void npp_usb_feature_write(const uint8_t data[15]);
#endif

static const uint8_t configuration[] = {
#if NPP_USB_READONLY_MSC
    TUD_CONFIG_DESCRIPTOR(
        1, 2, 0, TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN + TUD_MSC_DESC_LEN, 0, 100),
#elif CFG_TUD_CDC
    TUD_CONFIG_DESCRIPTOR(
        1, 3, 0, TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN + TUD_CDC_DESC_LEN, 0, 100),
#else
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN, 0, 100),
#endif
    // Full-speed interrupt endpoint: request one USB frame (1 ms) polling.
    TUD_HID_DESCRIPTOR(0, 4, HID_ITF_PROTOCOL_NONE, sizeof(reports), 0x81, 16, 1),
#if NPP_USB_READONLY_MSC
    TUD_MSC_DESCRIPTOR(1, 5, 0x02, 0x82, 64),
#elif CFG_TUD_CDC
    TUD_CDC_DESCRIPTOR(1, 0, 0x82, 8, 0x03, 0x83, 64),
#endif
};

static char serial_number[13];
static const char language[] = {0x09, 0x04, 0};
static const char* strings[] = {
    language, "N++ Embedded SDK", "N++ HID device", serial_number, "HID", "Read-only disk"};
static bool installed;

uint8_t const* tud_hid_descriptor_report_cb(uint8_t instance) {
    (void)instance;
    return reports;
}

uint16_t tud_hid_get_report_cb(uint8_t instance,
                               uint8_t report_id,
                               hid_report_type_t report_type,
                               uint8_t* buffer,
                               uint16_t length) {
    (void)instance;
#if NPP_USB_FEATURE_CHANNEL
    if (report_id == 4 && report_type == HID_REPORT_TYPE_FEATURE && length >= 15) {
        npp_usb_feature_read(buffer);
        return 15;
    }
#endif
    (void)report_id;
    (void)report_type;
    (void)buffer;
    (void)length;
    return 0;
}

void tud_hid_set_report_cb(uint8_t instance,
                           uint8_t report_id,
                           hid_report_type_t report_type,
                           uint8_t const* buffer,
                           uint16_t length) {
    (void)instance;
#if NPP_USB_FEATURE_CHANNEL
    if (report_id == 4 && report_type == HID_REPORT_TYPE_FEATURE && length == 15)
        npp_usb_feature_write(buffer);
#endif
    (void)report_id;
    (void)report_type;
    (void)buffer;
    (void)length;
}

bool npp_hal_sdk_usb_start(void) {
    if (installed)
        return true;
#if NPP_USB_READONLY_MSC
    if (!npp_hal_sdk_msc_init())
        return false;
#endif
    uint8_t mac[6];
    if (esp_efuse_mac_get_default(mac) != ESP_OK)
        return false;
    snprintf(serial_number,
             sizeof(serial_number),
             "%02X%02X%02X%02X%02X%02X",
             mac[0],
             mac[1],
             mac[2],
             mac[3],
             mac[4],
             mac[5]);
    const tinyusb_config_t config = {
        .device_descriptor = NULL,
        .string_descriptor = strings,
        .string_descriptor_count = sizeof(strings) / sizeof(strings[0]),
        .external_phy = false,
        .configuration_descriptor = configuration,
    };
    installed = tinyusb_driver_install(&config) == ESP_OK;
    return installed;
}

bool npp_hal_sdk_usb_mounted(void) {
    return installed && tud_mounted();
}

bool npp_hal_sdk_usb_ready(void) {
    return installed && tud_mounted() && tud_hid_ready();
}

bool npp_hal_sdk_usb_report(uint64_t report, uint64_t payload) {
    if (!npp_hal_sdk_usb_ready())
        return false;
    uint8_t bytes[8];
    unsigned size;
    switch (report) {
    case 1:
        if ((payload & UINT64_C(0xff00)) != 0)
            return false;
        size = 8;
        break;
    case 2:
        if ((payload >> 40) || (payload & 255) > 31)
            return false;
        size = 5;
        break;
    case 3:
        if (payload >> 48)
            return false;
        size = 6;
        break;
#if NPP_USB_MEDIA
    case 5:
        if (payload > 0x03ff)
            return false;
        size = 2;
        break;
#endif
    default:
        return false;
    }
    for (unsigned i = 0; i < size; ++i)
        bytes[i] = (uint8_t)(payload >> (i * 8));
    if (report == 2 || report == 3) {
        unsigned start = report == 2 ? 1 : 0;
        for (unsigned i = start; i < start + 4; ++i)
            if (bytes[i] == 128)
                return false;
    }
    return tud_hid_report((uint8_t)report, bytes, size);
}
