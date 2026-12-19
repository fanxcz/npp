# EasyASM backend adoption plan

Approved direction: N++ remains a C++20 compiler and owns frontend, semantic analysis, optimization, runtime and target selection. EasyASM remains a standalone C17 assembler with a stable C ABI. A future C++20 adapter connects N++ backend requests to the pinned EasyASM API.

## Current implementation evidence
- [x] Optional C++20 adapter wrapper around the versioned EasyASM C ABI.
- [x] Adapter byte and invalid-input diagnostic smoke test.
- [x] Dedicated Linux CI workflow pinned to an exact EasyASM commit.
- [x] Target-neutral scalar IR with virtual registers, labels, calls, locals and typed print operations.
- [x] AST lowering for integer/bool/string scalars, local declarations and assignments, arithmetic/bitwise operations, comparisons and short-circuit boolean expressions.
- [x] Linear-scan register allocation using callee-saved x86-64 registers with stack spilling.
- [x] RBP-relative local stack slots and aligned function frames.
- [x] System V AMD64 integer/pointer argument registers for calls with up to six arguments; callee-saved register preservation.
- [x] N++ functions, return values, if/else, while, integer range-for, break and continue.
- [x] Runtime printing for signed integers, booleans, string literals and NUL-terminated string values.
- [x] ELF64 relocatable object emission, system-linker integration and CLI execution test.
- [ ] Full N++ IR parity: floats, aggregates, pointer dereference/store, division/remainder, shifts, external/variadic calls and more than six arguments.
- [ ] General relocation/section support, Windows PE/COFF, ARM64 and full platform ABI coverage.
## Delivery sequence
1. Version the C ABI and document ownership, errors and buffers.
2. Implement sections, symbols and relocations in EasyASM.
3. Add an opt-in N++ adapter with an exact EasyASM dependency pin.
4. Implement System V AMD64 ABI support and differential tests.
5. Add Microsoft x64 ABI and Windows PE/COFF support.
6. Add AArch64 encoding, ELF relocations and AAPCS64.
7. Integrate diagnostics and build/run into native and web IDEs.

## Safety and compatibility
- Existing N++ native emitter stays default and fallback.
- Default N++ builds must work with EasyASM absent.
- No inline assembly until an explicitly unsafe construct requires declared inputs, outputs, clobbers, memory and stack effects.
- No target is advertised until end-to-end executable CI passes.

## Release gates
| Release | Required result |
|---|---|
| N++ 4.1 | Versioned adapter contract and optional x86-64 prototype |
| EasyASM 0.3 | Sections, symbols, relocations and validated ELF object model |
| EasyASM 0.5 / N++ 4.2 | Opt-in x86-64 adapter with ABI and differential tests |
| EasyASM 0.6 | AArch64 encoder and ELF AArch64 tests |
| N++ 5.0 | Multi-target backend only for targets passing end-to-end CI |