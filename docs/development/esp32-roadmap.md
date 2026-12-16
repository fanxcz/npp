# N++ on ESP32 — implementation and roadmap

[Platform support](platform-support.md) · [Current C FFI](../language/ffi.md) · [Embedded SDK](../../native/README.md) · [Pult Native 6](https://github.com/fanxcz/pultesp32s3)

## Current 4.0 development source

The embedded C backend emits C for a documented subset of N++ and uses a target toolchain to compile and link it. It supports signed and unsigned integers, booleans, scalar records, fixed arrays with checked indexing, typed pointers, immutable strings, functions and structured control flow. It does not provide the desktop runtime, arbitrary dynamic allocation, general generics or a direct Xtensa/RISC-V machine-code emitter.

Two independent build paths exist:

- Freestanding RAM ELF/BIN for ESP32, S2, S3, C3 and C6, with a small startup and linker script. Do not write RAM images to Flash.
- Persistent firmware with ESP-IDF 5.5.2, using the embedded SDK component and optional hardware adapters. The [examples](../../examples/esp32/SDK.md) document GPIO, USB, HTTP, BLE and related APIs.

N++ Embedded CLI supports board lists, build, backup-protected flash, monitor, ELF inspection, external GDB and a host HAL simulator. Studio exposes these workflows.

## Pult Native 6

The current Pult source includes a binary protocol controller in N++, private Wi-Fi and authenticated local HTTP, optional BLE, HID, and separate FAT, OTA and read-only MSC builds. ESP-IDF/TinyUSB still implement the hardware layer. Other Pult board variants use the legacy/portable path; they are not automatically compatible with V6.

## Remaining work

1. Complete exact-revision CI for the compiler, SDK and Pult; keep hardware validation separate.
2. Test the firmware on a spare ESP32-S3 with a verified full backup. Record profile, chip, flash size, USB, Wi-Fi, BLE, filesystem and OTA results separately.
3. Validate peripheral timing, memory budgets and target ABI across supported chips.
4. Develop and test a direct machine-code/object backend and independent startup/driver support before claiming an SDK without ESP-IDF.
5. Expand board profiles, virtual peripherals and tooling; the graph editor and browser lab are separate development work.

## References

- [ESP-IDF chip comparison](https://docs.espressif.com/projects/esp-idf/en/v5.0.9/esp32s2/hw-reference/chip-series-comparison.html)
- [Espressif USB peripheral overview](https://docs.espressif.com/projects/esp-iot-solution/en/latest/usb/usb_overview/usb_overview.html)
- [ESP-IDF build system](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/build-system.html)
