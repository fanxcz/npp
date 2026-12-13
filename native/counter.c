#include <stdint.h>

uint64_t npp_hal_cycles(void) {
    uint32_t ticks;
#ifdef __riscv
    __asm__ volatile("csrr %0, mcycle" : "=r"(ticks));
#else
    __asm__ volatile("rsr.ccount %0" : "=a"(ticks));
#endif
    return ticks;
}

// Reserved at the bottom of the linker-defined DRAM region.
extern volatile uint32_t _heartbeat;
void npp_hal_trace(uint64_t value) {
    _heartbeat = (uint32_t)value;
}
