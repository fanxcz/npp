# EasyASM and N++: Assembly Integration

**Status:** architecture and documentation integration only. EasyASM is a separate Linux x86-64 assembler. The N++ compiler does not yet import assembly source files, lower inline assembly blocks, or link EasyASM output into Native backend executables.

## Responsibilities

| Component | Responsibility |
|---|---|
| N++ frontend | Lexing, parsing, type checking, language semantics |
| N++ bytecode VM | Portable execution of supported N++ programs |
| N++ LLVM backend | Broader target and FFI integration through the configured toolchain |
| N++ Native backend | Built-in x86-64 Windows PE and Linux ELF generation for its documented subset |
| EasyASM | Explicit low-level x86-64 source assembly, raw code bytes, minimal Linux ELF output, optional JIT allocation |

N++ already has a native instruction emitter at src/compiler/backend/native/x64_emitter.hpp. It emits into the N++ CodeImage and uses N++'s own label/fixup and executable-image writers. EasyASM has a different API and currently writes a minimal Linux ELF executable. Replacing the N++ emitter with EasyASM without matching these contracts would break supported targets.

## Current interoperability

The N++ source tree documents:
- extern "C" fn for LLVM-path FFI;
- no extern support in the built-in Native subset;
- no stable asm! block or @naked source syntax;
- no direct assembler invocation in the default N++ build.

The existing examples/ffi.npp demonstrates ordinary C ABI FFI, not an EasyASM integration. It must not be used as evidence that the compiler accepts assembly blocks.

## Suggested staged integration

### Stage A — Stable external library boundary

- Keep EasyASM as a separately built C17 library.
- Pin an exact EasyASM release or commit before any N++ CI job depends on it.
- Define a versioned C ABI and ownership rules for tasm_result.
- Make the wrapper report diagnostics without leaking internal pointers.
- Test Linux x86-64 first. The current EasyASM implementation is Linux-only.

### Stage B — Safe compiler-facing adapter

- Add an explicit opt-in feature gate; no silent assembler execution during ordinary compilation.
- Define a typed IR node for an assembly block only after syntax and semantics are approved.
- Require declared inputs, outputs, clobbers, stack effects, and target ABI.
- Reject unsupported instructions and relocations during semantic validation.
- Never infer register liveness or memory effects from comments or source text.

### Stage C — Native image integration

- Teach the object/image layer to accept code fragments and relocation records.
- Resolve local and external symbols through a single relocation model.
- Support Windows PE and Linux ELF independently.
- Verify System V AMD64 and Microsoft x64 calling conventions, including shadow space, stack alignment, preserved registers, and unwind constraints.
- Preserve the existing emitter until byte-level and executable parity is proven.

## ABI differences

| Property | System V AMD64 (Linux) | Microsoft x64 (Windows) |
|---|---|---|
| Integer args 1–4 | RDI, RSI, RDX, RCX | RCX, RDX, R8, R9 |
| Caller-provided shadow space | No | 32 bytes |
| Stack alignment at call boundary | 16 bytes | 16 bytes, plus shadow-space rule |
| Common preserved GPRs | RBX, RBP, R12–R15 | RBX, RBP, RDI, RSI, R12–R15 |
| Return integer | RAX | RAX |

The table is a high-level reminder, not a complete ABI specification. Floating-point/vector arguments, varargs, aggregate returns, unwind metadata, and platform-specific system calls require separate rules.

## Security model

Assembly and JIT code are native code. They can read/write the process address space, issue system calls, corrupt state, and terminate the process. W^X memory permissions reduce one class of memory-permission risk; they do not sandbox code. N++ must not expose untrusted assembly execution as a safe language feature.

## Validation gates before claiming integration

- API compatibility test against the pinned EasyASM version.
- Byte-level tests against NASM for every accepted instruction shape.
- Relocation tests for local and external symbols.
- Differential execution tests against the LLVM backend where semantics overlap.
- Windows PE and Linux ELF smoke tests.
- ABI tests for register preservation, stack alignment, and function arguments.
- Negative tests proving unsupported syntax fails clearly.
- CI tests with EasyASM absent to prove the base N++ build remains independent.

## References

- [EasyASM repository](https://github.com/fanxcz/easyasm)
- [EasyASM language reference](https://github.com/fanxcz/easyasm/blob/main/docs/LANGUAGE.md)
- [EasyASM encoding notes](https://github.com/fanxcz/easyasm/blob/main/docs/ENCODING.md)
- [N++ native backend](tooling/native-backend.md)
- [N++ compiler pipeline](architecture/compiler-pipeline.md)
- [Intel Software Developer's Manual](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html)
