# N++ Studio 0.4 — development

New: N++ LSP integration (completion, diagnostics, hover, references, definition, signature, outline, formatting, restricted open-file rename), project commands, Git status/diff, serial send and single-channel plotter, explicit full-flash backup and same-device verified recovery, and native Espressif USB discovery. COM enumeration never probes/reset automatically; use Probe to verify the chip. A matching S3 with 4 MB flash and 2 MB PSRAM is labeled SuperMini-compatible, not uniquely identified by USB. Hardware functions remain unverified on physical boards. The editor uses Tkinter; Qt migration, debugger, emulator remain planned.

## Desktop frontend

The main Studio frontend uses Python 3.10+ and Tkinter for a multiline editor with system fonts, tabs, line numbers, source highlighting, light/dark themes, project browser, search, undo, build output and an integrated serial monitor. N++ remains the compiler and firmware language.

## Run

- Source checkout: run START-DESKTOP.bat in this directory on Windows, or `python3 studio/studio.py` from the repository root on Linux/macOS. Build N++ in build/ first or install it; NPP_COMPILER may point to a compatible compiler.
- Windows ZIP: download the Studio desktop artifact from Actions, extract the inner ZIP, run START.bat. Python 3.10+ with Tcl/Tk is required; the package includes the compiler and SDK. No PowerShell scripts or SDL are needed for the editor.
- Install serial tools from the UI; for firmware builds launch within an activated ESP-IDF 5.5 shell. See README-RU.txt for Russian instructions.

The full firmware flash command is destructive to existing layouts. Use a spare board or first make a verified backup. No automatic flash is performed. Probe verifies the selected chip, not the exact board profile. Python and C/C++ text editing is supported; only N++ and Python have execution commands. Syntax highlighting is basic; LSP, a full debugger and physical-board validation are outstanding.

## Experimental N++-only interface (0.2)

The earlier SDL editor remains available through START.bat in this source directory and start.sh. It is not the primary frontend.

# N++ Studio 0.2 (development)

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
pyserial and esptool using SETUP-TOOLS.bat (Windows) or python3 -m pip
install 'esptool>=5,<6' pyserial. Arduino is not required for this IDE. For a
firmware source use an absolute path, e.g. examples/esp32/main/blink.npp
resolved inside your checkout. The default editor example is a desktop app.
The embedded build invokes the N++ C emitter through the existing SDK
CMake project. Select a supported chip explicitly; USB-UART adapters cannot
reliably identify the actual controller until probed in ROM mode. Scan USB lists ports and automatically fills a unique port; an empty selection
is refreshed periodically. Probe identifies supported chips using esptool flash-id.
Serial monitor runs in the launch terminal; Ctrl+] exits.

The Flash button requires a matching probe, typing FLASH and a successful build.
The chip is probed again before flashing. It writes
the SDK's bootloader/partition table/application, not just an application
update. This can invalidate existing firmware and filesystem layouts.
Use a spare board or back up its entire flash using esptool first. Do not
flash an installed Pult board without a verified backup. No automatic
flash, erase, OTA, or recovery is performed.

## Current limitations

Synchronous compiler/device operations block the UI; errors appear in the
launch terminal. No integrated graphical serial monitor, editor caret/selection, full
syntax tokenizer, LSP integration, debug adapter, or hardware emulator yet.
The SDK backend uses C translation and native peripheral drivers.

## Windows package

Extract the complete ZIP, then run studio/START.bat. A prebuilt Studio executable
and the matching compiler, runtime sources and SDL DLLs are packaged by CI.
For desktop compilation you still need a working LLVM/Clang toolchain.
For embedded compilation use an ESP-IDF 5.5 environment shell. Install the
serial tools in the same Python environment that launches Studio.

0.4 also restores editor session preferences, provides a hierarchical project tree and a buffer find/replace command. The Windows ZIP includes pyserial. Recovery checks SHA-256, flash size, chip and MAC, and requires explicit confirmation. No physical flash tests are performed by CI.
