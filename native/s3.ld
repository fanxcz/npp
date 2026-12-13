ENTRY(_start)
MEMORY {
    iram (rx) : ORIGIN = 0x40380000, LENGTH = 64K
    dram (rw) : ORIGIN = 0x3fca0000, LENGTH = 16K
}
SECTIONS {
    .text : { KEEP(*(.entry)) *(.literal .literal.* .text .text.*) . = ALIGN(4); } > iram
    .data : { *(.rodata* .data* .sdata* .srodata*) . = ALIGN(4); } > dram
    .bss (NOLOAD) : { *(.bss* .sbss* COMMON) } > dram
    ASSERT(SIZEOF(.bss) == 0, "No BSS initialization in RAM profile")
    _heartbeat = ORIGIN(dram);
    _stack_top = ORIGIN(dram) + LENGTH(dram);
    ASSERT(SIZEOF(.data) == 0, "Single segment image cannot load data")
}
