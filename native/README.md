# N++ Embedded — RAM tools and persistent firmware SDK

The 4.0 source line has two different embedded paths. The original freestanding RAM tools below use GNU cross-compilers and no ESP-IDF runtime. The persistent firmware SDK uses ESP-IDF 5.5.2 and N++ modules in `native/idf/stdlib`. See the [SDK guide](../examples/esp32/SDK.md) and [Embedded CLI](#experimental-embedded-cli). A RAM BIN cannot be flashed as an application image.

## Freestanding RAM targets

**Author** · [fanxcz](https://github.com/fanxcz)

The RAM driver uses the N++ compiler, freestanding GNU C, assembly startup and a RAM linker script. No Arduino, IDF or PlatformIO runtime is linked. Toolchain archive digests come from [Espressif metadata](https://github.com/espressif/esp-idf/blob/v5.5.2/tools/tools.json). Espressif distributes the GNU tools. The independent single-segment image writer follows the [image specification](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/firmware-image-format.html).

## Build with Python 3.12

On Windows use ASCII paths for the Studio installation and native project,
including the build directory (spaces are supported). The Windows compiler
and cross-toolchain do not consistently handle non-ASCII paths.

From a checkout with the compiler built in build/, select the toolchain for each architecture once.

```sh
python3 native/native.py --install
./build/npp build-s3 native/blink.npp
python3 native/native.py --target esp32c3 --install
python3 native/native.py --compiler build/npp --target esp32c3
python3 -m esptool --chip esp32c3 image-info build/esp32c3/program.ram.bin
```

Studio users can select Native SDK, install the matching compiler, open heartbeat.npp, select a target chip and press RAM. The S3 Lab shows the last S3 build and checks the address range, entry, padding, checksum and digest. A digest checks integrity only. Review code before execution. The optional RAM command resets the board, rechecks identity, and runs trusted code only after confirmation. The program itself can access hardware. Do not write a RAM BIN to flash. Use a spare device for testing.

## Measured output

Linux x64 with GCC 14.2.0 and esptool 5.7.0. All rows passed image-info checksum and digest verification. These sizes belong to these examples and flags.

| Target | CPU | Example | IRAM bytes | BIN bytes |
|---|---|---|---:|---:|
| ESP32 | Xtensa | heartbeat | 196 | 272 |
| ESP32-S2 | Xtensa | heartbeat | 192 | 272 |
| ESP32-S3 | Xtensa | blink | 300 | 368 |
| ESP32-S3 | Xtensa | buses | 760 | 832 |
| ESP32-S3 | Xtensa | i2c-demo | 904 | 976 |
| ESP32-C3 | RV32IMC | heartbeat | 228 | 304 |
| ESP32-C6 | RV32IMAC | heartbeat | 228 | 304 |

Each layout reserves 64 KiB for instructions and 16 KiB for stack and the trace word. BSS and initialized data are rejected. The portable heartbeat increments a debugger-visible word at _heartbeat using the cycle counter. Only S3 has peripheral access. There are no physical test results, flash boot, watchdog initialization, interrupt vectors, PSRAM, native USB or radio drivers in this build. Check memory layout and ROM state against your chip revision before any execution.

## N++ modules

The driver combines the modules with one fn run(). Peripherals follow the [S3 reference manual](https://www.espressif.com/sites/default/files/documentation/esp32-s3_technical_reference_manual_en.pdf). Pins are logical GPIO numbers. Verify your wiring and board variant.

| Module | Interface and limits |
|---|---|
| timer | elapsed_cycles(start, now) handles one 32-bit wrap. wait_cycles(count) busy-waits up to 2147483647 cycles. |
| gpio | gpio_output(pin, initial), gpio_write and gpio_read use GPIO4 through 8. gpio4_begin and gpio4_set support the indicator example. |
| pwm | pwm4(high, low, pulses) generates blocking software pulses on GPIO4. |
| uart | uart0_send(byte, attempts) polls the ROM-configured UART0 FIFO. This is separate from USB Serial/JTAG. |
| spi | spi_begin and spi_send(byte, half) write one mode-0 byte per transaction. GPIO5 clock, GPIO6 MOSI, GPIO7 CS. |
| i2c | i2c_write(address, byte) uses GPIO7 SCL and GPIO8 SDA with external pull-ups. Single controller, 7-bit address, bounded stretch wait and ACK check. Disconnect SPI before using this bus. |

Use native/test_widths.py and native/test_native.py with the host compiler path as argument. They exercise generated C with simulated register access. Run studio/test_lab.py to test damaged images, cancellation and device swaps without opening a port.

## Embedded codec

`modules/codec.npp` provides a CRC-16/CCITT-FALSE byte update and bounded signed-axis encoding for all RAM targets. Initialize CRC to 65535; update once per byte. CRC detects accidental corruption, not authenticity. `axis_encode` maps -127..127 to 0..254; 255 rejects out-of-range values. The host test checks the standard CRC vector and axis bounds. The embedded C emitter also accepts signed 64-bit scalar arithmetic; this is not a native Xtensa code generator or a USB/radio stack.

### Bounds and timing primitives

- `elapsed32(now, start)`: modular unsigned 32-bit elapsed milliseconds. Poll before a complete counter wrap (approximately 49.7 days).
- `deadline_due32(now, start, interval)`: compare elapsed milliseconds with an interval, using the same wrap constraint.
- `span_fits(offset, length, capacity)`: validate a byte range without adding offset and length; an empty range at capacity is valid. This is a bounds helper, not a flash driver.

The generated-C regression harness exercises these primitives alongside CRC and signed-axis encoding. These functions are experimental scalar SDK utilities; no claim of native USB, radio or flash support is made.

## Experimental embedded CLI

`npp embedded boards` lists RAM targets. `npp embedded build --board esp32s3 --ram native/blink.npp` generates RAM-only ELF/BIN. With ESP-IDF activated, `npp embedded build --board esp32s3 --project PATH` builds an existing IDF project (including Pult); `npp embedded monitor --port COM3 --project PATH` opens its monitor. `npp embedded flash --port COM3 --project PATH --confirm` validates the flash map and reads and verifies a full 4 MiB backup before writing the validated build outputs with esptool. Use a spare board: this can replace the existing partition layout. No RAM image is accepted for flash. These commands use ESP-IDF and its toolchain, not an independent persistent flash backend.

## Experimental aggregate support

The embedded C emitter now supports scalar record fields, value copies, fixed integer/bool arrays (1–4096 elements), checked indexing and plain stores, and typed pointers to integer/bool storage, including explicit dereference stores. The existing semantic analyzer checks borrowing and types. Dynamic array bounds use a GCC/Clang trap; raw pointers passed through FFI must be valid. Nested records, slices, dynamically allocated strings, generic functions, floating point and compound aggregate stores remain unsupported in this backend. Host C regression tests cover copies, index bounds and pointer writes.

Flash protection: bootloader and app headers must identify a 4 MiB S3, the device must report a MAC and capacity, and two full reads must match. Recovery metadata contains MAC, size and SHA-256. `--expected-mac` optionally binds the CLI to a previously probed board. The command writes the staged validated files only; no automatic erase or rebuild occurs.

## ELF inspection and external debugger

`npp embedded inspect --elf build/program.elf` reports ELF32 load segments, byte counts, permissions and zero-fill size for Xtensa and RISC-V. Counts are ELF segments, not a measured runtime heap or exact flash usage. The report now includes executable, writable and zero-fill segment totals and writable/executable warnings. Use `--max-load-file 1441792 --max-load-memory 2500000` for static CI budgets; a breach returns nonzero. Start the target-specific OpenOCD yourself, then use `npp embedded debug --elf build/program.elf --confirm` to connect GDB on localhost:3333. Use `--batch` for registers/backtrace and detach. This is an external GDB integration, not an independent hardware debugger. Studio exposes both tools in its Embedded menu.

Immutable, NUL-terminated UTF-8 strings are supported in the embedded emitter as borrowed C string pointers, with literals, equality, byte length and bounded byte access. No allocation, concatenation, string mutation or embedded NUL support. FFI strings must be valid NUL-terminated storage. Fixed-array `len` is supported. Dynamic array indexes are evaluated once before trapping on out-of-range values.

## Host peripheral simulator

`npp embedded simulate --source native/simulate_demo.npp --steps 100` compiles trusted N++ code to a host executable linked to a virtual GPIO, timer, rising-edge interrupt and watchdog model. It prints timestamped JSON events and uses no real serial port or GPIO. Studio exposes the same command for the current file. This is a deterministic application/HAL model, not an Xtensa instruction emulator or a radio simulator. Requires a host C compiler; `--cc` can select GCC/Clang. Arbitrary firmware must be trusted, and programs that loop without HAL calls are stopped by a host timeout.
