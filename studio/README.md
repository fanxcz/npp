# N++ Studio 1.0 Preview

Studio for the N++ 4.0 development line. Download published packages or successful Actions artifacts; the compiler source version does not imply a published Studio release.

## Release candidate quick start

- **Windows x64:** extract the full archive into an ASCII path such as
  `C:\NppStudio` and run `START.bat`. Python/Tk, pyserial and esptool are included.
- **Linux x86-64 / macOS arm64:** extract the archive and run `./START.sh`
  with Python 3.12 and Tk. Pyserial is included. Install `esptool==5.7.0`
  into the same Python environment for image inspection and device tools.
- Use the **Native SDK** controls to install the pinned Espressif GNU tools,
  open `native/blink.npp`, select ESP32-S3 and build RAM. No Arduino,
  PlatformIO or ESP-IDF environment is required.

From the package root, the equivalent CLI commands are:

```sh
python3 native/native.py --install
./bin/npp build-s3 native/blink.npp build/s3
python3 -m esptool --chip esp32s3 image-info build/s3/program.ram.bin
```

On Windows use `python\python.exe` and `bin\npp.exe`. Match the reported
checksum and validation hash against `image-info`; the S3 Lab also checks the
image layout and entry. Rebuilding in a second output directory should produce
the same RAM BIN. The debug ELF may include build paths.

### Three-minute interview demo

1. Open a desktop `.npp` example and show live diagnostics and completion.
2. Open `native/blink.npp`; build RAM and show the entry point, IRAM usage
   and image SHA-256 in the S3 Lab. Explain how the compiler emits C and the
   pinned Xtensa toolchain links it without an SDK runtime.
3. Show Serial Monitor connect/send/disconnect on an approved serial device,
   or show the software-loopback test result. The RAM example drives external
   GPIO4; it does not print on USB Serial/JTAG. Neither the serial loopback nor
   image inspection executes firmware on a board. Do not flash the RAM BIN.

**Author** · fanxcz

Windows source checkout — run START.bat at the repository root with Python 3.12 and Tk. The Windows Actions package includes a local Python runtime and Studio.exe. Extract the entire package before starting. On Linux and macOS use ./START.sh with Python 3.12 and Tk. Install serial support separately if needed.

Use Native SDK → Install verified Xtensa GCC, open the GPIO4 example, then press RAM. This builds a RAM-only experiment under build/s3 beside your source. Never flash this BIN. See native/README.md. The IDF buttons still require the existing IDF project environment.

Files toggles the sidebar. Split opens a second view of the same buffer. Fold hides one brace block starting on the current line and restores it on the next press. Map toggles a clickable document overview. Use the primary pane for LSP navigation. Check uses system cc, c++, rustc, as or node for .c, .cpp, .rs, .s and .js. External GDB/OpenOCD integration and a deterministic host peripheral simulator are available through Embedded; neither is a built-in hardware debugger or CPU emulator.

## Current desktop features

N++ LSP integration (completion, diagnostics, hover, references, definition, signature, outline, formatting, restricted open-file rename), project commands, Git status/diff, serial send and single-channel plotter, explicit full-flash backup and same-device verified recovery, and native Espressif USB discovery. COM enumeration never probes/reset automatically; use Probe to verify the chip. A matching S3 with 4 MB flash and 2 MB PSRAM is labeled SuperMini-compatible, not uniquely identified by USB. Hardware functions remain unverified on physical boards. The editor uses Tkinter. The source debugger runs the tree interpreter. Click a line to set a breakpoint, then step or continue to inspect local values. Hardware register inspection uses the external OpenOCD toolchain.

## Embedded tools

The Embedded menu supports board enumeration, simulation of the current N++ file, ELF memory inspection with a graphical static segment report, external OpenOCD/GDB register inspection, IDF project build and verified-backup ESP32-S3 flashing. It can open the USB HID example. For persistent firmware install ESP-IDF 5.5.2 separately; the freestanding RAM build does not require the ESP-IDF runtime. Use trusted code, verify the board identity, and never flash a RAM BIN.

[SDK instructions](../native/README.md) · [Pult Native 6](https://github.com/fanxcz/pultesp32s3) · [Russian installation](../docs/getting-started/installation.ru.md)


## Historical SDL-based interface (0.2)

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

The Embedded menu supports board enumeration, S3 IDF project builds, and flashing with the CLI's image validation, double-read full backup and MAC check. The optional USB HID example builds a TinyUSB keyboard, relative mouse and four-axis gamepad with neutral reports only. This is a hardware-validation candidate, not an already verified device release.


### Studio workspace refresh

The editor has a restrained dark/light teal palette, dedicated **Project** and **Device** tabs, explicit run/build controls and a direct **ELF Memory** action. The explorer shows the current file count and scrolls independently; the device panel scrolls on smaller displays. Active source lines and console outcomes are color-coded with text labels. The status footer shows the selected file, position, encoding and task outcome. Memory reports describe static ELF segments, not live MCU heap. Flashing retains the explicit probe, confirmation and verified backup safeguards.

## Signal Lab: two desktop probes without a board

Use a trusted local N++ program, Python/Tk and a host C compiler (`cc` or
`gcc` on PATH). Both probes **compile and run native code**; this is not a
sandbox. They require neither serial access nor a network. They create a
snapshot; use Export JSON to save the event log and close the window to
finish the Studio task.

* Open `native/simulate_demo.npp` and select **Embedded → GPIO signal viewer…**.
  The steps are HAL reads/writes against virtual time, not measured voltages.
  After the first sample, the viewer holds the last observed value. Each row
  shows HIGH time and its percentage from the first observation to the end of
  the trace. No duty estimate is given for a zero-length interval.
* Open `firmware/native/main/controller.npp` from the Pult checkout, then
  **Embedded → Pult · virtual HID monitor…** and select `panels/studio.json`
  from that checkout. Each row is an independent V6 packet evaluated by the
  compiled controller with simulated authorization and USB readiness. The
  probe records the emitted report, payload and pulse; it never injects keys.
  The monitor accepts 1–12 buttons and checks key and media usages before
  simulation. Use `simulate_hid` with raw frames for rejection tests.

From the N++ repository, with the other checkout beside it:

```sh
python3 native/signal_lab.py build/npp native/simulate_demo.npp --json
python3 native/signal_lab.py build/npp ../pultesp32s3/firmware/native/main/controller.npp --panel ../pultesp32s3/panels/studio.json --json
python3 native/test_signal_lab.py build/npp ../pultesp32s3
```

## Workspace commands

Ctrl+` focuses the command line below Output. Press Enter to run a command in the current workspace using the system shell. Output and errors appear above the prompt. Each invocation has a fresh shell and closed standard input. Interactive programs need a separate terminal. Review commands before running them. Studio does not store command history.
