# N++ Development Platform

**Author** · [fanxcz](https://github.com/fanxcz)  
**Focus** · Embedded software, compiler backends and developer tools

The project connects a C++20 compiler to a desktop editor and a small freestanding runtime. A second project, [Pult](https://github.com/fanxcz/pultesp32s3), uses N++ functions to enforce motion limits and controller timeouts in an optional firmware build. Its working USB and radio transports still rely on vendor software.

## Five-minute interview walkthrough

| Time | Show | Explain |
|---|---|---|
| 0–1 min | Open native/heartbeat.npp in Studio | A typed function calls a hardware adapter through the N++ foreign-function interface. |
| 1–2 min | Select ESP32-C3 and build with RAM | The driver compiles C emitted from the typed AST for RV32IMC and links a separate startup routine. |
| 2–3 min | Select S3 and build buses.npp | Show the ELF, image entry point, 64 KiB instruction budget and the distinction between SHA-256 integrity and trust. |
| 3–4 min | Run studio/test_lab.py | Demonstrate that cancellation and a different device identity prevent RAM execution. No board is required. |
| 4–5 min | Open Pult firmware/npp/full.npp and tests/full_npp.cpp | Explain clamping, signed magnitudes and recovery when the USB neutral report fails. |

## Design decisions

The embedded backend widens arithmetic before evaluating expressions in C. For example, two unsigned 16-bit operands may otherwise promote to signed int before multiplication. The result is narrowed at each operation. See native/test_widths.py for portable boundary cases.

The image writer uses one IRAM segment and rejects initialized data and BSS. This keeps the loader small but prevents ordinary global state. The portable example writes its counter to a linker-reserved memory word. Live startup, clock configuration and pin timing still require hardware verification.

## Evidence

[Measured sizes and build instructions](../native/README.md) · [Compiler source](../src/compiler/backend/embedded_c.cpp) · [Device safety tests](../studio/test_lab.py)

For a hardware interview, bring a spare board, known-good USB cable and a verified recovery image. If no board is available, demonstrate the reproducible host tests and describe exactly where simulation ends.
