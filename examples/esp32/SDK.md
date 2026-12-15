# Experimental N++ ESP32 SDK

ESP-IDF 5.5 builds the generated C and supplies the native drivers. Firmware application logic lives in a single .npp file with fn run(). Use explicit u64 and bool locals and extern "C" declarations. The desktop runtime is not linked.

Windows: open ESP-IDF command prompt, set NPP_COMPILER to the absolute path to npp.exe, then run BUILD.bat esp32s3 main\sdk_demo.npp. Linux: idf.py -B build-s3 set-target esp32s3; idf.py -B build-s3 -DNPP_SOURCE=/absolute/path/firmware.npp build.

HAL functions (declare as extern "C" fn):
- npp_hal_pin_output(pin: u64) -> bool
- npp_hal_pin_input(pin: u64) -> bool
- npp_hal_pin_write(pin: u64, level: bool) -> bool
- npp_hal_pin_read(pin: u64) -> bool (false also on invalid pin)
- npp_hal_micros() -> u64
- npp_hal_delay_ms(milliseconds: u64)
- npp_hal_nvs_init() -> bool (never erases NVS automatically)
- npp_hal_store(key: u64, value: u64) -> bool
- npp_hal_load(key: u64, fallback: u64) -> u64
- npp_hal_uart1_init(tx: u64, rx: u64, baud: u64) -> bool
- npp_hal_uart1_write(value: u64) -> bool
- npp_hal_uart1_read() -> u64 (256 means no byte)
- npp_hal_pwm_start(pin: u64, hz: u64, duty: u64) -> bool (10-bit duty)
- npp_hal_adc_read(channel: u64) -> u64 (ADC1 channel, UINT64_MAX on error)
- npp_hal_wifi_start() -> bool (station initialization only, no connection)

Choose pins from the board schematic; valid GPIO numbers are not necessarily safe on a particular board. Avoid flash, PSRAM, USB and strapping pins. This SDK does not yet expose SPI, I2C, BLE, USB HID, Wi-Fi credentials or network transport. Hardware validation is pending. Flashing the example can overwrite an existing Pult installation; back up first and use a spare board.

The build matrix includes ESP32-C6 as an experimental target. Both the blink and NVS SDK examples are built by CI; hardware support requires separate verification.

## Embedded standard profile (experimental)

The example project automatically selects `native/idf/stdlib` via NPP_STD_DIR when emitting C. The separate profile keeps desktop `std.crypto` unchanged. The profile includes all 15 named module files plus GPIO and IPv4 network helpers. GPIO, NVS, memory statistics, SHA-256 (mbedTLS), task sleep/count, IRQ counters, task watchdog and Wi-Fi status have IDF-backed calls. USB/HID, BLE, FAT, HTTP, WebSocket, network and OTA include policy/codec or capacity helpers; they do not yet provide full device, radio, file, socket or firmware-update drivers. Build `main/embedded_demo.npp` to exercise linkage without changing GPIO or persistent memory. A host simulation and target build matrix verify ABI and policy; physical hardware testing is still required. For integration use the `native/idf/components/npp_sdk` component and set NPP_STD_DIR when emitting C.

The SDK additionally exposes WPA2 AP start/stop, bounded IPv4 TCP client operations, streaming OTA with trusted SHA-256 and explicit activation, and FAT file operations on an existing wear-levelled partition named `nppfat`. No automatic format or migration of SPIFFS partitions is performed. FAT names are restricted to ASCII 8.3; raw buffers passed through FFI must be valid for their declared lengths. OTA requires a suitable inactive OTA slot and an independently trusted image hash; hashing alone is not a signature check. All are experimental until target builds and device tests succeed.
