# N++ Studio 1.0 preview · ESP32-S3 RAM experiment

Target profile is an ESP32-S3 SuperMini with 4 MiB flash, 2 MiB PSRAM and USB Serial/JTAG. This experiment uses internal RAM only. USB IDs cannot establish the exact board. Do not write program.ram.bin to flash or use it for Pult recovery.

Use Python 3.12 and the repository compiler. From the repository root run

```
python native/test_native.py build/npp
python native/native.py --install
python native/native.py --compiler build/npp native/blink.npp
```

On Windows use build/npp.exe. The installer verifies the archive against the SHA256 in toolchains.json, derived from [Espressif tools metadata](https://github.com/espressif/esp-idf/blob/v5.5.2/tools/tools.json). Alternatively put xtensa-esp-elf-gcc and objcopy on PATH. The toolchain is third-party GNU software distributed by Espressif. No IDF, Arduino, PlatformIO or proprietary radio libraries are linked.

The driver combines the following N++ sources with a user fn run(), then invokes emit-embedded-c, freestanding Xtensa GCC and a single-segment ROM image writer. These are build-time modules, not import names.

* gpio.npp provides gpio4_begin(), gpio4_set(bool) and gpio4_level(). Only GPIO4 is configured. Check your board schematic and disconnect conflicting hardware.
* timer.npp provides elapsed_cycles(start, now) for two 32-bit cycle samples and wait_cycles(count) for up to 2147483647 cycles. Frequency depends on boot state.
* pwm.npp provides pwm4(high, low, pulses) after gpio4_begin(). CPU busy-wait timing includes software overhead.

See [S3 reference manual](https://www.espressif.com/sites/default/files/documentation/esp32-s3_technical_reference_manual_en.pdf) for IO MUX, GPIO matrix and memory map, and [image format](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/firmware-image-format.html) for the header. The example uses call0, 64 KiB IRAM and a separate 16 KiB stack. Static data and BSS are rejected. ELF and RAM BIN are written under build/s3. No on-device execution has been verified. Watchdog state, interrupts, cache setup, flash boot, PSRAM, radio, USB and other peripheral drivers remain outside this profile. ESP32/S2 require distinct Xtensa layouts and C3/C6 need RISC-V startup and tools. Use the existing IDF examples for those boards.
