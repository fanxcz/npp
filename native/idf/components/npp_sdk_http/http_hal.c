/* Fixed routes: GET /api, POST /api, binary /ws. Single server-task dispatch. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "sdkconfig.h"
#include "esp_http_server.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#if !CONFIG_HTTPD_WS_SUPPORT || !CONFIG_HTTPD_WS_PRE_HANDSHAKE_CB_SUPPORT
#error Enable WebSocket and pre-handshake authentication support
#endif
void npp_fw_http_dispatch(uint64_t kind);
static httpd_handle_t server;
static uint8_t secret[32], input[4096], output[4096];
static size_t input_len, output_len;
static httpd_req_t* current;
static TaskHandle_t owner;
static bool websocket, replied;
static esp_err_t sent;

static bool own_request(void) {
    return current && xTaskGetCurrentTaskHandle() == owner && !replied;
}
static bool authorized(httpd_req_t* req) {
    char token[33];
    if (httpd_req_get_hdr_value_len(req, "X-Npp-Token") != 32 ||
        httpd_req_get_hdr_value_str(req, "X-Npp-Token", token, sizeof(token)) != ESP_OK)
        return false;
    unsigned difference = 0;
    for (unsigned i = 0; i < 32; ++i)
        difference |= (uint8_t)token[i] ^ secret[i];
    return difference == 0;
}
static esp_err_t deny(httpd_req_t* req) {
    httpd_resp_set_status(req, "403 Forbidden");
    httpd_resp_sendstr(req, "Forbidden");
    return ESP_FAIL;
}
uint64_t npp_hal_sdk_http_length(void) {
    return own_request() ? input_len : 0;
}
uint64_t npp_hal_sdk_http_byte(uint64_t index) {
    return own_request() && index < input_len ? input[index] : 256;
}
bool npp_hal_sdk_http_append(uint64_t byte) {
    if (!own_request() || byte > 255 || output_len >= sizeof(output))
        return false;
    output[output_len++] = (uint8_t)byte;
    return true;
}
bool npp_hal_sdk_http_reply(uint64_t status) {
    if (!own_request())
        return false;
    const char* line;
    switch (status) {
    case 200:
        line = "200 OK";
        break;
    case 400:
        line = "400 Bad Request";
        break;
    case 403:
        line = "403 Forbidden";
        break;
    case 409:
        line = "409 Conflict";
        break;
    case 500:
        line = "500 Internal Server Error";
        break;
    default:
        return false;
    }
    replied = true;
    if (websocket) {
        if (status != 200) {
            sent = ESP_FAIL;
            return false;
        }
        httpd_ws_frame_t frame = {
            .type = HTTPD_WS_TYPE_BINARY, .payload = output, .len = output_len};
        sent = httpd_ws_send_frame(current, &frame);
    } else {
        httpd_resp_set_status(current, line);
        httpd_resp_set_type(current, "application/octet-stream");
        httpd_resp_set_hdr(current, "Cache-Control", "no-store");
        httpd_resp_set_hdr(current, "X-Content-Type-Options", "nosniff");
        sent = httpd_resp_send(current, (const char*)output, output_len);
    }
    return sent == ESP_OK;
}
static esp_err_t dispatch(httpd_req_t* req, uint64_t kind) {
    current = req;
    owner = xTaskGetCurrentTaskHandle();
    websocket = kind == 3;
    replied = false;
    output_len = 0;
    sent = ESP_FAIL;
    npp_fw_http_dispatch(kind);
    if (!replied && !websocket) {
        output_len = 0;
        npp_hal_sdk_http_reply(500);
    }
    current = NULL;
    owner = NULL;
    input_len = 0;
    output_len = 0;
    return sent;
}
static esp_err_t api(httpd_req_t* req) {
    if (!authorized(req))
        return deny(req);
    if (req->content_len > sizeof(input)) {
        httpd_resp_set_status(req, "413 Payload Too Large");
        httpd_resp_sendstr(req, "Too large");
        return ESP_FAIL;
    }
    input_len = 0;
    while (input_len < req->content_len) {
        int count = httpd_req_recv(req, (char*)input + input_len, req->content_len - input_len);
        if (count <= 0)
            return ESP_FAIL;
        input_len += (size_t)count;
    }
    return dispatch(req, req->method == HTTP_GET ? 1 : 2);
}
static esp_err_t ws_auth(httpd_req_t* req) {
    return authorized(req) ? ESP_OK : deny(req);
}
static esp_err_t ws(httpd_req_t* req) {
    if (req->method == HTTP_GET)
        return ESP_OK;
    httpd_ws_frame_t frame = {0};
    if (httpd_ws_recv_frame(req, &frame, 0) != ESP_OK || !frame.final ||
        frame.type != HTTPD_WS_TYPE_BINARY || frame.len > sizeof(input))
        return ESP_FAIL;
    frame.payload = input;
    if (frame.len && httpd_ws_recv_frame(req, &frame, sizeof(input)) != ESP_OK)
        return ESP_FAIL;
    input_len = frame.len;
    return dispatch(req, 3);
}
bool npp_hal_sdk_http_start(uint8_t* token, uint64_t length) {
    if (server || !token || length != 32)
        return false;
    for (unsigned i = 0; i < 32; ++i)
        if (!((token[i] >= '0' && token[i] <= '9') || (token[i] >= 'a' && token[i] <= 'f')))
            return false;
    memcpy(secret, token, sizeof(secret));
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 3;
    config.recv_wait_timeout = 3;
    config.send_wait_timeout = 3;
    if (httpd_start(&server, &config) != ESP_OK) {
        server = NULL;
        memset(secret, 0, sizeof(secret));
        return false;
    }
    const httpd_uri_t get = {.uri = "/api", .method = HTTP_GET, .handler = api};
    const httpd_uri_t post = {.uri = "/api", .method = HTTP_POST, .handler = api};
    const httpd_uri_t socket = {.uri = "/ws",
                                .method = HTTP_GET,
                                .handler = ws,
                                .is_websocket = true,
                                .ws_pre_handshake_cb = ws_auth};
    if (httpd_register_uri_handler(server, &get) == ESP_OK &&
        httpd_register_uri_handler(server, &post) == ESP_OK &&
        httpd_register_uri_handler(server, &socket) == ESP_OK)
        return true;
    httpd_stop(server);
    server = NULL;
    memset(secret, 0, sizeof(secret));
    return false;
}
bool npp_hal_sdk_http_stop(void) {
    if (!server || (current && xTaskGetCurrentTaskHandle() == owner))
        return false;
    if (httpd_stop(server) != ESP_OK)
        return false;
    server = NULL;
    memset(secret, 0, sizeof(secret));
    return true;
}
