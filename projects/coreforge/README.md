# CoreForge CF-32

[Launch the workbench](https://fanxcz.github.io/npp/coreforge/) · [Portable bundle](https://fanxcz.github.io/npp/coreforge/CoreForge.zip)

CoreForge is a small educational RV32IM computer by fanxcz. It runs guest instructions against a bounded byte array. The Blender motherboard illustrates the virtual machine. It is not an Espressif chip or a wiring guide.

## First run

Open index.html, select the GPIO example and press **Пуск**. Pin 14 toggles six times on and off. Click an instruction address to pause before execution. Use **Шаг** to retire one instruction. Registers changed since the last redraw are amber. The memory inspector accepts hexadecimal addresses. Export NDJSON to Virtual Lab or Scope 02. Use the same board pin in the circuit as the program.

The browser accepts little-endian flat RV32IM BIN at address zero or ELF32 ET_EXEC with PT_LOAD segments addressed by virtual address within RAM. x2 starts just beyond RAM. EBREAK and ECALL terminate a run. Other traps stop at the faulting PC. No compressed instructions, supervisor mode, MMU, CSR extensions, boot ROM or SoC firmware are provided. Flash stores one binary in browser storage. Reset clears RAM. The machine clock advances one microsecond per step plus delay requests. The display caps each wait at one wall-clock second.

## Native runner

On Windows extract the whole ZIP. Run Start-CoreForge.cmd for the graphical browser workbench or Run-Native.cmd for the Windows x64 console demo. Drag a flat CF-32 binary onto Run-Native.cmd to test your own program. Only last-run.ndjson is replaced. Linux x64 users can run:

```sh
chmod +x coreforge
./coreforge < blink.bin > trace.ndjson
```

The native C++23 runner uses 256 KiB RAM, a 1,000,000 instruction limit, fixed ADC 2048 and no interactive input. It accepts raw little-endian images only. Its last JSON row includes all registers. Stop codes 1 and 2 mean EBREAK and ECALL. Codes 3, 4 and 5 indicate illegal instruction, alignment or bus faults. Stop 0 means the instruction limit was reached.

## Device registers

Use aligned word accesses relative to 0x10000000.

| Offset | Action |
|---|---|
| 0 | UART byte FIFO read or write |
| 4 | GPIO output bit mask, pins 0–31 |
| 8 | Digital input bit mask |
| 12 | Read virtual microseconds or add milliseconds on write |
| 16 | Read 12-bit ADC |
| 20 | Consume one byte from the Pult V6 queue, zero if empty |
| 24 | Remaining Pult bytes |
| 28 | Write rising-edge mask or read and clear latched edges |
| 32 | Watchdog command latch only |

Load Pult JSON after reset, before starting the program. The HID example consumes complete frames and writes their opcode to the GPIO mask. Inputs are never sent to an operating system. There is no live radio or USB interface.

## N++ lab profile

The strict line-oriented teaching compiler emits RV32IM for a subset of the existing N++ demo. It accepts fn run(), constant GPIO writes, delays, UART literals, a single-level counter loop and the demo interrupt/watchdog calls. One statement per line. All variables occupy one 32-bit register, including the demo u64 counter. No general N++ type checker or library resolver runs here. Interrupts latch a bitmask. Watchdog commands do not implement a reset timer.

## Build and verification

Run sh build.sh on Linux with GCC 14, GNU binutils and Python 3. Run python3 build_web.py and node test.js for cross-runtime tests. The browser decoder is generated from the marked C++ subset. The Windows target uses MinGW when installed or a fixed-base PE32+ linker for this freestanding target only. The offline bundle includes prebuilt executables. Rebuild the board from the npp project root with blender -b --factory-startup -P projects/coreforge/motherboard.py.

## ROM monitor and WebAssembly

**ROM · UART** starts a small bare-metal RV32I guest. Type 1 or 0 to drive IO14, i to read the input switch, q to halt. This is a monitor, not a multitasking OS.

**WASM** exports the current N++ teaching program. The module imports cf32.read(address) → i32 and cf32.write(address,value). Its run(fuel) export stops on completion or exhaustion of the supplied instruction budget. Use a small positive integer such as 10000. It is not a general backend for the full N++ compiler. See test.js for an executable host example.

## Browser-only memory and transaction models

The memory selector accepts hexadecimal offsets within RAM, 2 MiB PSRAM at 0x20000000 and the read-only 4 MiB image window at 0x30000000. PSRAM clears on restart. The browser storage slot is separate and limited to 1 MiB. The native CLI does not implement these windows.

At IO+36 write an SPI command in bits 31–24 with a 24-bit address. Read the register for the result. Command 03 reads one image byte and 9F returns a simulated ID. At IO+40 select I²C device 0x50 in bits 22–16, index in 15–8 and data in 7–0. Set bit 31 for write. Read back the selected byte or 0xffffffff on a missing device. The EEPROM lasts only for the current machine instance. These are register-level models without waveform or bus timing simulation.
