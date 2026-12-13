#include <stdint.h>
#include <stdbool.h>

// ESP32-S3 only. Keep the scope of writes limited to the example pad.
#define REG(address) (*(volatile uint32_t *)(address))
void npp_hal_gpio4_output(void) {
    REG(0x6000400c) = 1u << 4;
    REG(0x60004564) = 256; // GPIO matrix software output
    REG(0x60009014) = (REG(0x60009014) & ~(7u << 12)) | (1u << 12) | (1u << 9);
    REG(0x60004024) = 1u << 4;
}
void npp_hal_gpio4_write(bool high) {
    if (high) REG(0x60004008) = 1u << 4;
    else REG(0x6000400c) = 1u << 4;
}
bool npp_hal_gpio4_read(void) { return (REG(0x6000403c) & (1u << 4)) != 0; }
uint64_t npp_hal_cycles(void) {
    uint32_t value;
    __asm__ volatile ("rsr.ccount %0" : "=a"(value));
    return value;
}
