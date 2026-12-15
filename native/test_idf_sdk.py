"""Host C ABI and policy tests for the embedded standard profile."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
ENV = dict(os.environ, NPP_STD_DIR=str(ROOT / "idf/stdlib"))
IMPORTS = "import std.embedded\nimport std.usb\nimport std.hid\nimport std.wifi\nimport std.ble\nimport std.fat\nimport std.http\nimport std.websocket\nimport std.network\nimport std.gpio\nimport std.flash\nimport std.psram\nimport std.crypto\nimport std.ota\nimport std.tasks\nimport std.interrupts\nimport std.watchdog\n" + "import std.usb_device\nimport std.hid_device\nimport std.http_server\nimport std.ble_mailbox\n"

with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    source = work / "sdk.npp"
    source.write_text(IMPORTS + "\nfn run() {}\n")
    code = subprocess.check_output([sys.argv[1], "emit-embedded-c", str(source)], env=ENV, text=True)
    harness = work / "test.c"
    harness.write_text(code + """
#include <assert.h>

static bool http_live, ble_live;
static uint64_t response_byte, response_status;
bool npp_hal_sdk_http_start(uint8_t *token, uint64_t length) {
    if (!token || length != 32 || http_live) return false;
    http_live = true; return true;
}
bool npp_hal_sdk_http_stop(void) { if (!http_live) return false; http_live = false; return true; }
uint64_t npp_hal_sdk_http_length(void) { return http_live ? 1 : 0; }
uint64_t npp_hal_sdk_http_byte(uint64_t index) { return http_live && index == 0 ? 65 : 256; }
bool npp_hal_sdk_http_append(uint64_t byte) { if (!http_live || byte > 255) return false; response_byte = byte; return true; }
bool npp_hal_sdk_http_reply(uint64_t status) { if (!http_live) return false; response_status = status; return true; }
bool npp_hal_sdk_ble_start(uint8_t *token, uint64_t length) { if (!token || length != 16 || ble_live) return false; ble_live = true; return true; }
bool npp_hal_sdk_ble_ready(void) { return ble_live; }
int64_t npp_hal_sdk_ble_take(uint8_t *data, uint64_t capacity) {
    if (!ble_live || !data || !capacity) return -1;
    data[0] = 42; return 1;
}
static uint64_t usb_report_id, usb_payload;
bool npp_hal_sdk_usb_start(void) { return true; }
bool npp_hal_sdk_usb_ready(void) { return true; }
bool npp_hal_sdk_usb_report(uint64_t report, uint64_t payload) {
    usb_report_id = report;
    usb_payload = payload;
    return true;
}
uint64_t npp_hal_sdk_chip_info(uint64_t f) { return f == 1 ? 2 : 9; }
uint64_t npp_hal_sdk_micros(void) { return 100; }
bool npp_hal_sdk_gpio_mode(uint64_t p, bool o) { return p == 4 && o; }
bool npp_hal_sdk_gpio_write(uint64_t p, bool h) { return p == 4 && h; }
uint64_t npp_hal_sdk_gpio_read(uint64_t p) { return p == 4 ? 1 : 2; }
static bool ap_started, tcp_open;
bool npp_hal_sdk_wifi_ap_start(uint8_t *ssid, uint64_t sl, uint8_t *pass, uint64_t pl, uint64_t channel) {
    if (!ssid || !pass || sl != 4 || pl != 8 || channel != 1) return false;
    ap_started = true; return true;
}
bool npp_hal_sdk_wifi_ap_stop(void) { if (!ap_started) return false; ap_started = false; return true; }
uint64_t npp_hal_sdk_wifi_ap_clients(void) { return ap_started ? 0 : UINT64_MAX; }
bool npp_hal_sdk_tcp_connect(uint64_t ip, uint64_t port, uint64_t timeout) {
    if (ip != UINT64_C(0xc0a80401) || port != 80 || timeout != 1000) return false;
    tcp_open = true; return true;
}
int64_t npp_hal_sdk_tcp_send(uint8_t *data, uint64_t length) { return tcp_open && data ? (int64_t)length : -1; }
int64_t npp_hal_sdk_tcp_receive(uint8_t *data, uint64_t length) { return tcp_open && data && length ? 0 : -1; }
void npp_hal_sdk_tcp_close(void) { tcp_open = false; }
bool npp_hal_sdk_wifi_connected(void) { return false; }
int64_t npp_hal_sdk_wifi_rssi(void) { return -128; }
static bool fat_mounted;
bool npp_hal_sdk_fat_mount(void) { fat_mounted = true; return true; }
bool npp_hal_sdk_fat_unmount(void) { fat_mounted = false; return true; }
int64_t npp_hal_sdk_fat_read(uint8_t *name, uint64_t n, uint64_t o, uint8_t *data, uint64_t len) {
    return fat_mounted && name && n && !o && data ? (int64_t)len : -1;
}
int64_t npp_hal_sdk_fat_write(uint8_t *name, uint64_t n, uint64_t o, uint8_t *data, uint64_t len) {
    return fat_mounted && name && n && !o && data ? (int64_t)len : -1;
}
bool npp_hal_sdk_fat_remove(uint8_t *name, uint64_t n) { return fat_mounted && name && n; }
uint64_t npp_hal_sdk_flash_size(void) { return 4194304; }
bool npp_hal_sdk_nvs_init(void) { return true; }
bool npp_hal_sdk_nvs_set(uint64_t k, uint64_t v) { return k == 1 && v == 42; }
bool npp_hal_sdk_nvs_get(uint64_t k, uint64_t *v) { if (k != 1 || !v) return false; *v = 42; return true; }
uint64_t npp_hal_sdk_psram(uint64_t f) { return f == 0 ? 2097152 : 1048576; }
bool npp_hal_sdk_sha256(uint8_t *input, uint64_t len, uint8_t *output) { (void)input; (void)len; (void)output; return false; }
uint64_t npp_hal_sdk_ota_capacity(void) { return 1048576; }
static bool ota_live, ota_verified;
bool npp_hal_sdk_ota_begin(uint64_t size, uint8_t *digest, uint64_t length) {
    if (!digest || length != 32 || size != 10 || ota_live) return false;
    ota_live = true; return true;
}
bool npp_hal_sdk_ota_write(uint8_t *data, uint64_t length) { return ota_live && data && length == 10; }
bool npp_hal_sdk_ota_finish(void) { if (!ota_live) return false; ota_live = false; ota_verified = true; return true; }
bool npp_hal_sdk_ota_activate(void) { if (!ota_verified) return false; ota_verified = false; return true; }
void npp_hal_sdk_ota_abort(void) { ota_live = false; ota_verified = false; }
void npp_hal_sdk_sleep(uint64_t ms) { assert(ms == 1); }
uint64_t npp_hal_sdk_task_count(void) { return 3; }
bool npp_hal_sdk_irq_attach(uint64_t p) { return p == 4; }
bool npp_hal_sdk_irq_detach(uint64_t p) { return p == 4; }
uint64_t npp_hal_sdk_irq_take(uint64_t p) { return p == 4 ? 2 : UINT64_MAX; }
bool npp_hal_sdk_watchdog_add(void) { return true; }
bool npp_hal_sdk_watchdog_feed(void) { return true; }
bool npp_hal_sdk_watchdog_remove(void) { return true; }

int main(void) {
    uint8_t test_token[32] = {0}, packet[128] = {0};
    assert(!npp_fw_http_server_start(test_token, 31));
    assert(npp_fw_http_server_start(test_token, 32));
    assert(npp_fw_http_request_length() == 1 && npp_fw_http_request_byte(0) == 65);
    assert(npp_fw_http_request_byte(1) == 256);
    assert(!npp_fw_http_response_append(256));
    assert(npp_fw_http_response_append(65) && response_byte == 65);
    assert(npp_fw_http_response_send(200) && response_status == 200);
    assert(npp_fw_http_server_stop());
    assert(!npp_fw_ble_mailbox_start(test_token, 15));
    assert(npp_fw_ble_mailbox_start(test_token, 16) && npp_fw_ble_mailbox_ready());
    assert(npp_fw_ble_mailbox_take(packet, 129) == -1);
    assert(npp_fw_ble_mailbox_take(packet, 128) == 1 && packet[0] == 42);
    assert(npp_fw_usb_device_start() && npp_fw_usb_device_ready());
    assert(npp_fw_hid_device_mouse(1, 2, 3, 4, 5));
    assert(usb_report_id == 2 && usb_payload == UINT64_C(0x0504030201));
    assert(!npp_fw_hid_device_mouse(1, 128, 0, 0, 0));
    assert(npp_fw_hid_device_gamepad(1, 2, 3, 4, 0xabcd));
    assert(usb_report_id == 3 && usb_payload == UINT64_C(0xabcd04030201));
    assert(npp_fw_hid_device_keyboard(2, 4));
    assert(usb_report_id == 1 && usb_payload == UINT64_C(0x40002));
    assert(npp_fw_hid_device_neutral(3) && usb_payload == 0);
    assert(!npp_fw_hid_device_neutral(4));
    assert(npp_fw_embedded_cores() == 2);
    assert(npp_fw_embedded_span_fits(UINT64_MAX - 1, 1, UINT64_MAX));
    assert(!npp_fw_embedded_span_fits(UINT64_MAX - 1, 2, UINT64_MAX));
    assert(npp_fw_usb_endpoint_valid(0x81, 64));
    assert(!npp_fw_usb_endpoint_valid(0x80, 64));
    assert(npp_fw_hid_axis_wire(-127) == 129);
    assert(npp_fw_hid_axis_wire(-128) == 256);
    assert(npp_fw_hid_mouse_pack(1, 2, 3, 4, 5) == UINT64_C(0x0504030201));
    assert(npp_fw_hid_gamepad_pack(1, 2, 3, 4, 0xabcd) == UINT64_C(0xabcd04030201));
    assert(npp_fw_hid_modifier_mask(231) == 128);
    assert(npp_fw_wifi_passphrase_length(8));
    assert(!npp_fw_wifi_passphrase_length(7));
    assert(!npp_fw_wifi_connected() && npp_fw_wifi_rssi() == -128);
    assert(npp_fw_ble_scan_window_valid(16, 8));
    assert(!npp_fw_ble_scan_window_valid(8, 16));
    assert(npp_fw_fat_sector_size_valid(512));
    assert(!npp_fw_fat_cluster_size_valid(3));
    uint8_t file_name[] = "TEST.TXT", file_data[4] = {0};
    assert(npp_fw_fat_mount());
    assert(npp_fw_fat_write(file_name, 8, 0, file_data, 4) == 4);
    assert(npp_fw_fat_read(file_name, 8, 0, file_data, 4) == 4);
    assert(npp_fw_fat_write(file_name, 8, 4194304, file_data, 4) == -1);
    assert(npp_fw_fat_remove(file_name, 8) && npp_fw_fat_unmount());
    assert(npp_fw_http_admit(true, true, 9, 8) == 413);
    assert(npp_fw_http_admit(false, true, 0, 8) == 403);
    assert(npp_fw_websocket_client_frame(9, true, true, 125, 1024));
    assert(!npp_fw_websocket_client_frame(9, true, true, 126, 1024));
    assert(npp_fw_websocket_unmask(0x55, 0x44332211, 1) == 0x77);
    assert(npp_fw_network_ipv4(192, 168, 4, 1) == UINT64_C(0xc0a80401));
    assert(!npp_fw_network_port_valid(0));
    uint8_t ssid[] = "Pult", password[] = "test1234", network_data[4] = {0};
    assert(!npp_fw_wifi_ap_start(ssid, 4, password, 7, 1));
    assert(npp_fw_wifi_ap_start(ssid, 4, password, 8, 1));
    assert(npp_fw_wifi_ap_clients() == 0 && npp_fw_wifi_ap_stop());
    assert(!npp_fw_network_tcp_connect(0, 80, 1000));
    assert(npp_fw_network_tcp_connect(UINT64_C(0xc0a80401), 80, 1000));
    assert(npp_fw_network_tcp_send(network_data, 4) == 4);
    assert(npp_fw_network_tcp_receive(network_data, 4) == 0);
    assert(npp_fw_network_tcp_send(network_data, 4097) == -1);
    npp_fw_network_tcp_close();
    assert(npp_fw_gpio_output(4) && !npp_fw_gpio_output(1000));
    assert(npp_fw_gpio_read(4) == 1);
    assert(npp_fw_flash_size() == 4194304);
    assert(!npp_fw_flash_span_valid(4194304, 1));
    uint64_t value = 0;
    assert(npp_fw_flash_settings_init());
    assert(npp_fw_flash_settings_set(1, 42));
    assert(npp_fw_flash_settings_get(1, &value) && value == 42);
    assert(!npp_fw_flash_settings_get(1000000000, &value));
    assert(npp_fw_psram_total() == 2097152);
    const char *check = "123456789";
    uint64_t crc = 65535;
    for (; *check; ++check) crc = npp_fw_crypto_crc16_byte(crc, (uint8_t)*check);
    assert(crc == 0x29b1);
    assert(npp_fw_ota_chunk_fits(1023, 1, 1024));
    assert(!npp_fw_ota_chunk_fits(1024, 1, 1024));
    assert(!npp_fw_ota_chunk_fits(0, 1, 1048577));
    uint8_t digest[32] = {0}, payload[10] = {0};
    assert(!npp_fw_ota_begin(0, digest, 32));
    assert(!npp_fw_ota_begin(10, digest, 31));
    assert(!npp_fw_ota_activate());
    assert(npp_fw_ota_begin(10, digest, 32));
    assert(!npp_fw_ota_write(payload, 4097));
    assert(npp_fw_ota_write(payload, 10));
    assert(npp_fw_ota_finish() && npp_fw_ota_activate());
    npp_fw_ota_abort();
    assert(npp_fw_tasks_count() == 3);
    npp_fw_tasks_sleep(1);
    assert(npp_fw_interrupts_attach_rising(4) && npp_fw_interrupts_take(4) == 2);
    assert(npp_fw_interrupts_detach(4));
    assert(npp_fw_watchdog_subscribe() && npp_fw_watchdog_feed() && npp_fw_watchdog_unsubscribe());
}
""")
    binary = work / "test"
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", str(harness), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print("PASS: generated C for 21 embedded modules against a simulated HAL")
