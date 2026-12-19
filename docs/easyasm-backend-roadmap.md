# EasyASM backend adoption plan

Approved direction: N++ remains a C++20 compiler and owns frontend, semantic analysis, optimization, runtime and target selection. EasyASM remains a standalone C17 assembler with a stable C ABI. A future C++20 adapter connects N++ backend requests to the pinned EasyASM API.

## Current implementation evidence
- [x] Optional C++20 adapter wrapper around the versioned EasyASM C ABI (source-text to bytes, owning result buffer, line diagnostics).
- [x] Adapter byte and invalid-input diagnostic smoke test.
- [x] Dedicated Linux CI workflow pinned to an exact EasyASM commit.
- [ ] N++ AST/IR lowering into EasyASM assembly; the current adapter is not yet a compiler backend.
- [ ] Relocatable object sections/symbols and System V ABI integration.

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