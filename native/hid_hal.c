/* Pult V6 host probe. The generated controller only sees a memory buffer. */
#include <stdbool.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

uint64_t npp_fw_native_handle(bool, bool, uint64_t, bool);
uint64_t npp_fw_native_pulse_ms(void);
static uint8_t frame[8];
static uint64_t report, payload;
static bool pulse, emitted;

uint64_t npp_hal_native_byte(uint64_t index) {
    return index < sizeof frame ? frame[index] : 256;
}
bool npp_hal_native_emit(uint64_t id, uint64_t data, bool hold) {
    emitted = true;
    report = id;
    payload = data;
    pulse = hold;
    return true;
}
bool npp_hal_native_neutral(void) {
    return npp_hal_native_emit(0, 0, false);
}
static int nibble(char ch) {
    if (ch >= '0' && ch <= '9')
        return ch - '0';
    if (ch >= 'a' && ch <= 'f')
        return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F')
        return ch - 'A' + 10;
    return -1;
}
int main(int argc, char** argv) {
    if (argc < 2 || argc > 65)
        return 2;
    for (int i = 1; i < argc; ++i) {
        if (strlen(argv[i]) != 16)
            return 2;
        for (size_t j = 0; j < sizeof frame; ++j) {
            int hi = nibble(argv[i][2 * j]);
            int lo = nibble(argv[i][2 * j + 1]);
            if (hi < 0 || lo < 0)
                return 2;
            frame[j] = (uint8_t)(hi * 16 + lo);
        }
        pulse = emitted = false;
        report = payload = 0;
        uint64_t status = npp_fw_native_handle(true, true, sizeof frame, true);
        printf("{\"status\":%" PRIu64 ",\"emitted\":%s,\"report\":%" PRIu64 ",\"payload\":%" PRIu64
               ",\"pulse_ms\":%" PRIu64 "}\n",
               status,
               emitted ? "true" : "false",
               report,
               payload,
               pulse ? npp_fw_native_pulse_ms() : UINT64_C(0));
    }
    return 0;
}
