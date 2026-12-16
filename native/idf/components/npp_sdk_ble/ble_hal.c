/* NimBLE encrypted-write GATT mailbox, one pending packet, no HID side effects.
 * Just Works pairing does not authenticate the peer against an active MITM.
 * The application must provision the per-boot token out of band.
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "nvs_flash.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "os/os_mbuf.h"
#include "freertos/FreeRTOS.h"

static const ble_uuid128_t service_uuid = BLE_UUID128_INIT(
    0x11, 0x24, 0x31, 0x56, 0x99, 0xa0, 0x42, 0x77, 0x90, 0xa1, 0x33, 0x6a, 0x00, 0x01, 0x70, 0xbe);
static const ble_uuid128_t write_uuid = BLE_UUID128_INIT(
    0x11, 0x24, 0x31, 0x56, 0x99, 0xa0, 0x42, 0x77, 0x90, 0xa1, 0x33, 0x6a, 0x00, 0x02, 0x70, 0xbe);
static uint8_t secret[16], pending[128], own_address;
static size_t pending_len;
static bool started, synchronized;
static portMUX_TYPE mailbox_lock = portMUX_INITIALIZER_UNLOCKED;

static int receive(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt* ctx, void* arg) {
    (void)conn;
    (void)attr;
    (void)arg;
    if (ctx->op != BLE_GATT_ACCESS_OP_WRITE_CHR)
        return BLE_ATT_ERR_UNLIKELY;
    size_t size = OS_MBUF_PKTLEN(ctx->om);
    if (size <= 16 || size > 144)
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    uint8_t data[144];
    if (os_mbuf_copydata(ctx->om, 0, (int)size, data) != 0)
        return BLE_ATT_ERR_UNLIKELY;
    unsigned difference = 0;
    for (unsigned i = 0; i < 16; ++i)
        difference |= data[i] ^ secret[i];
    if (difference)
        return BLE_ATT_ERR_INSUFFICIENT_AUTHOR;
    portENTER_CRITICAL(&mailbox_lock);
    if (pending_len) {
        portEXIT_CRITICAL(&mailbox_lock);
        return BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    pending_len = size - 16;
    memcpy(pending, data + 16, pending_len);
    portEXIT_CRITICAL(&mailbox_lock);
    return 0;
}

static const struct ble_gatt_chr_def characteristics[] = {
    {.uuid = &write_uuid.u,
     .access_cb = receive,
     .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_ENC},
    {0}};
static const struct ble_gatt_svc_def services[] = {{.type = BLE_GATT_SVC_TYPE_PRIMARY,
                                                    .uuid = &service_uuid.u,
                                                    .characteristics = characteristics},
                                                   {0}};

static void advertise(void);
static int gap_event(struct ble_gap_event* event, void* arg) {
    (void)arg;
    if ((event->type == BLE_GAP_EVENT_CONNECT && event->connect.status != 0) ||
        event->type == BLE_GAP_EVENT_DISCONNECT || event->type == BLE_GAP_EVENT_ADV_COMPLETE) {
        advertise();
    }
    return 0;
}
static void advertise(void) {
    struct ble_hs_adv_fields fields = {0};
    static const char name[] = "Npp-BLE";
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name = (const uint8_t*)name;
    fields.name_len = sizeof(name) - 1;
    fields.name_is_complete = 1;
    fields.uuids128 = &service_uuid;
    fields.num_uuids128 = 1;
    fields.uuids128_is_complete = 1;
    if (ble_gap_adv_set_fields(&fields) != 0)
        return;
    struct ble_gap_adv_params params = {0};
    params.conn_mode = BLE_GAP_CONN_MODE_UND;
    params.disc_mode = BLE_GAP_DISC_MODE_GEN;
    ble_gap_adv_start(own_address, NULL, BLE_HS_FOREVER, &params, gap_event, NULL);
}
static void host_sync(void) {
    if (ble_hs_id_infer_auto(0, &own_address) != 0)
        return;
    portENTER_CRITICAL(&mailbox_lock);
    synchronized = true;
    portEXIT_CRITICAL(&mailbox_lock);
    advertise();
}
static void host_reset(int reason) {
    (void)reason;
    portENTER_CRITICAL(&mailbox_lock);
    synchronized = false;
    pending_len = 0;
    portEXIT_CRITICAL(&mailbox_lock);
}
static void host_task(void* arg) {
    (void)arg;
    nimble_port_run();
    nimble_port_freertos_deinit();
}
bool npp_hal_sdk_ble_start(uint8_t* token, uint64_t length) {
    if (started || !token || length != 16 || nvs_flash_init() != ESP_OK)
        return false;
    if (nimble_port_init() != ESP_OK)
        return false;
    memcpy(secret, token, sizeof(secret));
    ble_svc_gap_init();
    ble_svc_gatt_init();
    if (ble_svc_gap_device_name_set("Npp-BLE") != 0 || ble_gatts_count_cfg(services) != 0 ||
        ble_gatts_add_svcs(services) != 0) {
        nimble_port_deinit();
        memset(secret, 0, sizeof(secret));
        return false;
    }
    ble_hs_cfg.sync_cb = host_sync;
    ble_hs_cfg.reset_cb = host_reset;
    ble_hs_cfg.sm_io_cap = BLE_HS_IO_NO_INPUT_OUTPUT;
    ble_hs_cfg.sm_bonding = 0;
    ble_hs_cfg.sm_mitm = 0;
    ble_hs_cfg.sm_sc = 1;
    started = true;
    nimble_port_freertos_init(host_task);
    return true;
}
bool npp_hal_sdk_ble_ready(void) {
    portENTER_CRITICAL(&mailbox_lock);
    bool ready = synchronized;
    portEXIT_CRITICAL(&mailbox_lock);
    return ready;
}
int64_t npp_hal_sdk_ble_take(uint8_t* data, uint64_t capacity) {
    if (!data || !capacity || capacity > 128)
        return -1;
    portENTER_CRITICAL(&mailbox_lock);
    if (pending_len > capacity) {
        portEXIT_CRITICAL(&mailbox_lock);
        return -1;
    }
    size_t length = pending_len;
    memcpy(data, pending, length);
    pending_len = 0;
    portEXIT_CRITICAL(&mailbox_lock);
    return (int64_t)length;
}
