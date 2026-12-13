# N++ on ESP32

[Platform support](platform-support.md) · [Current C FFI](../language/ffi.md) · [Pult firmware project](https://github.com/fanxcz/pultesp32s3)

The first goal is to run a small N++ program on the ESP32-S3 SuperMini. The program should drive a documented GPIO and print a startup message over serial. The experimental C backend is available as `npp emit-embedded-c file.npp`. The [ESP-IDF demo](../../examples/esp32) contains the supported build workflow. It accepts `u64`, `bool` and `void`, and does not link the desktop runtime. The current built-in compiler emits x86-64, and the current LLVM path has no validated ESP32 ABI, embedded runtime or firmware packaging.

## Implementation and remaining verification

1. **Generate C for a small subset.** The current emitter supports unsigned 64-bit arithmetic with wraparound, booleans, functions, branches and loops. It rejects signed arithmetic, shifts, division, and unsupported language constructs.
2. **Link it into ESP-IDF.** Build the generated translation unit with the Espressif toolchain as an ESP-IDF component. A small C entry point calls the exported N++ function. ESP-IDF handles startup, scheduling, drivers, the linker and firmware packaging.
3. **Expose a small C interface.** Provide a versioned wrapper for GPIO, a monotonic timer and serial logging. Begin with fixed-width scalar arguments and explicitly sized buffers. Record status codes at the boundary. Defer desktop runtime modules, dynamic allocation and strings that require the desktop ABI.
4. **Verify the same program in CI and on hardware.** Compile for an ESP32-S3 target in CI, assert ELF architecture and app partition fit, and compare a few generated functions against VM results. Flash a known board, confirm serial output, measure the GPIO toggle and verify that the board still boots after a power cycle.

The C backend reduces the initial toolchain work and can use the compiler already supported by ESP-IDF. A later direct object backend needs a verified Xtensa target, ABI and data layout. After S3 works, repeat the same tests on a RISC-V ESP32-C3.

## Use N++ inside Pult

Keep ESP-IDF or Arduino responsible for USB, BLE, networking and persistent storage. [Pult Portable](https://github.com/fanxcz/pultesp32s3/tree/main/firmware/portable) already uses generated C for motion bounds and the companion timeout, with tests for both limits. Move more logic after the flash size, RAM and timing of the embedded build are measured.

Keep the wire protocol independent of the language that implements it. Advertise a protocol version and supported features such as USB HID, BLE, mass storage and SD. Older Pult firmware can retain its current behavior. A newer client should hide or explain unavailable actions rather than assuming every board has the same USB device interfaces.

## Proposed board and host support

| Chip | Recommended Pult role | Limits |
| --- | --- | --- |
| ESP32-S3 | First target. Wi-Fi or BLE to the phone, native USB HID and storage to the computer | Select an explicit board profile for native USB pins, flash size, storage layout and optional peripherals |
| ESP32-S2 | Wi-Fi version with native USB HID and storage | No BLE |
| ESP32-C3 | Wi-Fi or BLE remote with a desktop companion | USB Serial/JTAG cannot expose Pult USB HID or mass storage |
| Classic ESP32 | Wi-Fi or BLE remote with a desktop companion | No native USB device peripheral |

Store pin assignments, USB capability, flash layout and safe defaults in board profiles. Keep input parsing and control logic in a common core with adapters for Wi-Fi, BLE, native USB and any desktop companion. A desktop companion is a separate deliverable for Windows, Linux and macOS. Test host input permissions and behavior on each OS. Keep the Android client and browser panel editor as the first supported user interfaces. List browser and iOS support only for features actually tested on them.

For the next Pult release, verify one complete hardware scenario on S3 before adding more boards. Transfer a small presentation to PULT, remount storage on the computer and switch a slide from the phone. For N++, publish a minimal repository example that builds and runs on a known board with the toolchain version recorded.

## References

- [ESP-IDF chip comparison](https://docs.espressif.com/projects/esp-idf/en/v5.0.9/esp32s2/hw-reference/chip-series-comparison.html)
- [Espressif USB peripheral overview](https://docs.espressif.com/projects/esp-iot-solution/en/latest/usb/usb_overview/usb_overview.html)
- [ESP-IDF build system](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/build-system.html)
