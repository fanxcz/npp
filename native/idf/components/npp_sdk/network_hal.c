/* Single-owner AP and TCP transport. No credentials in logs or source. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "lwip/sockets.h"
#include "lwip/inet.h"

static esp_netif_t* ap;
static bool wifi_owned;

bool npp_hal_sdk_wifi_ap_start(
    uint8_t* ssid, uint64_t ssid_len, uint8_t* pass, uint64_t pass_len, uint64_t channel) {
    if (wifi_owned || ap || !ssid || !pass || !ssid_len || ssid_len > 32 || pass_len < 8 ||
        pass_len > 63 || channel < 1 || channel > 11)
        return false;
    for (uint64_t i = 0; i < ssid_len; ++i)
        if (!ssid[i])
            return false;
    for (uint64_t i = 0; i < pass_len; ++i)
        if (pass[i] < 32 || pass[i] > 126)
            return false;
    if (nvs_flash_init() != ESP_OK)
        return false;
    esp_err_t status = esp_netif_init();
    if (status != ESP_OK && status != ESP_ERR_INVALID_STATE)
        return false;
    status = esp_event_loop_create_default();
    if (status != ESP_OK && status != ESP_ERR_INVALID_STATE)
        return false;
    // Do not assume ownership of an interface created by another application component.
    if (esp_netif_get_handle_from_ifkey("WIFI_AP_DEF"))
        return false;
    wifi_mode_t current;
    if (esp_wifi_get_mode(&current) == ESP_OK)
        return false;
    ap = esp_netif_create_default_wifi_ap();
    if (!ap)
        return false;
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&init) != ESP_OK)
        goto fail_netif;
    wifi_config_t config = {0};
    memcpy(config.ap.ssid, ssid, (size_t)ssid_len);
    memcpy(config.ap.password, pass, (size_t)pass_len);
    config.ap.ssid_len = (uint8_t)ssid_len;
    config.ap.channel = (uint8_t)channel;
    config.ap.max_connection = 4;
    config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    if (esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK ||
        esp_wifi_set_mode(WIFI_MODE_AP) != ESP_OK ||
        esp_wifi_set_config(WIFI_IF_AP, &config) != ESP_OK || esp_wifi_start() != ESP_OK) {
        esp_wifi_stop();
        esp_wifi_deinit();
        goto fail_netif;
    }
    wifi_owned = true;
    return true;
fail_netif:
    esp_netif_destroy_default_wifi(ap);
    ap = NULL;
    return false;
}

bool npp_hal_sdk_wifi_ap_stop(void) {
    if (!wifi_owned)
        return false;
    if (esp_wifi_stop() != ESP_OK)
        return false;
    if (esp_wifi_deinit() != ESP_OK)
        return false;
    esp_netif_destroy_default_wifi(ap);
    ap = NULL;
    wifi_owned = false;
    return true;
}

uint64_t npp_hal_sdk_wifi_ap_clients(void) {
    wifi_sta_list_t list;
    if (!wifi_owned || esp_wifi_ap_get_sta_list(&list) != ESP_OK)
        return UINT64_MAX;
    return list.num;
}

static int tcp = -1;

bool npp_hal_sdk_tcp_connect(uint64_t ip, uint64_t port, uint64_t timeout_ms) {
    if (tcp >= 0 || ip == 0 || ip > UINT32_MAX || port == 0 || port > 65535 || timeout_ms < 1 ||
        timeout_ms > 30000)
        return false;
    int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd < 0)
        return false;
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0)
        goto fail;
    struct sockaddr_in address = {0};
    address.sin_family = AF_INET;
    address.sin_port = htons((uint16_t)port);
    address.sin_addr.s_addr = htonl((uint32_t)ip);
    int status = connect(fd, (struct sockaddr*)&address, sizeof(address));
    if (status < 0) {
        if (errno != EINPROGRESS)
            goto fail;
        fd_set writable;
        FD_ZERO(&writable);
        FD_SET(fd, &writable);
        struct timeval wait = {.tv_sec = (long)(timeout_ms / 1000),
                               .tv_usec = (long)(timeout_ms % 1000) * 1000};
        if (select(fd + 1, NULL, &writable, NULL, &wait) != 1)
            goto fail;
        int error = 0;
        socklen_t length = sizeof(error);
        if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &length) != 0 || error)
            goto fail;
    }
    if (fcntl(fd, F_SETFL, flags) < 0)
        goto fail;
    struct timeval timeout = {.tv_sec = (long)(timeout_ms / 1000),
                              .tv_usec = (long)(timeout_ms % 1000) * 1000};
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) ||
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)))
        goto fail;
    tcp = fd;
    return true;
fail:
    close(fd);
    return false;
}

int64_t npp_hal_sdk_tcp_send(uint8_t* data, uint64_t length) {
    if (tcp < 0 || !data || !length || length > 4096)
        return -1;
    return send(tcp, data, (size_t)length, 0);
}

int64_t npp_hal_sdk_tcp_receive(uint8_t* data, uint64_t length) {
    if (tcp < 0 || !data || !length || length > 4096)
        return -1;
    return recv(tcp, data, (size_t)length, 0);
}

void npp_hal_sdk_tcp_close(void) {
    if (tcp >= 0) {
        close(tcp);
        tcp = -1;
    }
}
