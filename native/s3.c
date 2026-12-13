#include <stdint.h>
#include <stdbool.h>

// ESP32-S3 only. Keep the scope of writes limited to the example pad.
#define REG(address) (*(volatile uint32_t*)(address))
void npp_hal_gpio4_output(void) {
    REG(0x6000400c) = 1u << 4;
    REG(0x60004564) = 256; // GPIO matrix software output
    REG(0x60009014) = (REG(0x60009014) & ~(7u << 12)) | (1u << 12) | (1u << 9);
    REG(0x60004024) = 1u << 4;
}
void npp_hal_gpio4_write(bool high) {
    if (high)
        REG(0x60004008) = 1u << 4;
    else
        REG(0x6000400c) = 1u << 4;
}
bool npp_hal_gpio4_read(void) {
    return (REG(0x6000403c) & (1u << 4)) != 0;
}
// S3 GPIO matrix. Only expose the five experiment pads, excluding USB and flash.
bool npp_hal_config(uint64_t pin, bool drain, bool high) {
    if (pin < 4 || pin > 8)
        return false;
    const uint32_t p = (uint32_t)pin, mask = 1u << p;
    REG(0x60004028) = mask;
    REG(0x60004074 + 4 * p) = (REG(0x60004074 + 4 * p) & ~4u) | (drain ? 4u : 0u);
    REG(0x60004554 + 4 * p) = 256;
    REG(0x60009004 + 4 * p) = (REG(0x60009004 + 4 * p) & ~0x7180u) | 0x1200u;
    if (high)
        REG(0x60004008) = mask;
    else
        REG(0x6000400c) = mask;
    REG(0x60004024) = mask;
    return true;
}
void npp_hal_set(uint64_t pin, bool high) {
    if (pin < 4 || pin > 8)
        return;
    if (high)
        REG(0x60004008) = 1u << pin;
    else
        REG(0x6000400c) = 1u << pin;
}
bool npp_hal_sample(uint64_t pin) {
    return pin >= 4 && pin <= 8 && (REG(0x6000403c) & (1u << pin));
}
// UART0 inherits ROM configuration. No blocking on a full FIFO.
bool npp_hal_uart_try(uint64_t byte) {
    if (byte > 255 || ((REG(0x6000001c) >> 16) & 1023u) >= 127)
        return false;
    REG(0x60000000) = (uint32_t)byte;
    return true;
}
