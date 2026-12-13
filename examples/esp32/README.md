# N++ ESP32 firmware demo

This experimental example runs N++ control logic on ESP32 hardware. The host N++ compiler generates C from `main/blink.npp`. ESP-IDF compiles the result, provides drivers and builds the bootable image.

## Build

1. Build the N++ compiler from this checkout. See the [compiler setup guide](../../README.md).
2. Open an ESP-IDF 5.5 environment. Set `NPP_COMPILER` to the absolute path of that compiler.

```bash
export NPP_COMPILER=/absolute/path/to/npp
cd examples/esp32
idf.py set-target esp32s3
idf.py build
```

On Windows PowerShell, use `$env:NPP_COMPILER = 'C:\path\to\npp.exe'`.

The same example can be built with the ESP-IDF target `esp32s2`, `esp32c3` or `esp32`. Select the chip that matches your board. The default configuration uses the native USB serial console on S3, S2 and C3. On classic ESP32, connect through USB-to-UART. GPIO output is disabled by default. To blink an LED, pick a safe output pin from your board schematic and configure **N++ firmware demo → Optional GPIO output** using `idf.py menuconfig`.

## Verify with a development board

Use a spare board or back up your existing firmware and data first. This example uses a standard ESP-IDF layout and can replace a Pult installation.

```bash
idf.py -p PORT flash monitor
```

Look for `N++ firmware ready`. If you enabled an output pin, the generated loop toggles it every 500 ms. See [embedded compiler scope](../../docs/development/esp32-roadmap.md).
