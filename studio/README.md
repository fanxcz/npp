# N++ Studio 0.1 (development)

A source editor and ESP32 development front end written in N++ itself.
The compiler's existing native SDL runtime provides graphics and input;
external Espressif tools provide the hardware access. No JavaScript, Python,
or C++ application code is required by Studio.

## Launch

From a checkout with the N++ compiler built in build/, run studio/START.bat
on Windows or bash studio/start.sh on Linux/macOS. The launcher also accepts
NPP_COMPILER pointing to an installed compiler. A working LLVM fallback and
SDL2 (plus SDL2_ttf for readable source rendering) are required.

The editor shows a document and a selected line editor; click a line and
edit it in the bottom field. Insert/delete lines, undo/redo one edit,
search, save and save-as, check/build/run/format a saved file. This is a
line-oriented editor, not a fully featured multiline text widget.
It does not auto-save on exit.

## Embedded mode

Open the ESP-IDF 5.5 environment shell before launching Studio. Install
Arduino CLI for USB port listing and esptool for chip inspection. For a
firmware source use an absolute path, e.g. examples/esp32/main/blink.npp
resolved inside your checkout. The default editor example is a desktop app.
The embedded build invokes the N++ C emitter through the existing SDK
CMake project. Select a supported chip explicitly; USB-UART adapters cannot
reliably identify the actual controller until probed in ROM mode. Scan USB
lists ports, Probe runs esptool flash-id on a selected port.

The Flash button requires typing FLASH and a successful build. It writes
the SDK's bootloader/partition table/application, not just an application
update. This can invalidate existing firmware and filesystem layouts.
Use a spare board or back up its entire flash using esptool first. Do not
flash an installed Pult board without a verified backup. No automatic
flash, erase, OTA, or recovery is performed.

## Current limitations

Synchronous compiler/device operations block the UI; errors appear in the
launch terminal. No live serial monitor, editor caret/selection, full
syntax tokenizer, LSP integration, debug adapter, or hardware emulator yet.
The SDK backend uses C translation and native peripheral drivers.
