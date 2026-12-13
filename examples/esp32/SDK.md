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
