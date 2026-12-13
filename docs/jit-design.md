# JIT

JIT is optional. The main executable does not depend on Rust or Cranelift and builds as before.

## Boundary

```
AST → bytecode (already available) → CLIF → cranelift-jit → machine code
```

The VM and JIT share one lowering pass: bytecode remains their common IR. The JIT does not change language semantics: it uses the same `Value` representation, error format, and golden-test contract.

## Runtime Calls

JIT code does not own objects. All string and aggregate operations go through runtime extern functions:

- `npp_rt_print`, `npp_rt_str_concat`, `npp_rt_str_len`;
- `npp_rt_alloc`, `npp_rt_gc_barrier` when required;
- `npp_rt_raise(code, span)` для `NX5001…NX5005`.

Scalars (`i64`, `f64`, `bool`) live in registers. Pointers to `Value` are passed as `i64`.

## CLIF Types

| N++ | CLIF |
|---|---|
| `i64` | `i64` |
| `f64` | `f64` |
| `bool` | `i8` |
| `string`, `struct`, `array` | `i64` (pointer to a runtime object) |

Monomorphized generics already have concrete types after semantic analysis, so specialized versions do not require dynamic dispatch.

## Tiering

- Each function has a call counter in the VM.
- After N calls (32 by default), the function is compiled to CLIF and registered in `JITModule`.
- Subsequent calls go through the JIT function pointer.
- If the JIT cannot compile a function (unsupported opcode), its counter is reset and calls remain in the VM. On a type-guard mismatch, execution deoptimizes to the VM with the same arguments.

## Opcodes

Initial opcode set: Push*, Load/Store, integer and floating-point arithmetic, comparisons, Jmp/Jz, Call/Ret, and Print. Other operations (struct, slice, defer, match) currently use VM helpers. This simplifies the initial implementation without changing semantics.

## CLI

- `--jit` enables JIT for `npp run`.
- `--profile=game` sets the tiering threshold and disables selected checks in hot functions (only when golden-test results remain unchanged).
- `--no-jit` explicitly disables JIT even when it is built in.

## Parity

`tests/golden/` runs in four modes: x86-64 compiler, LLVM, VM, and JIT. The differential runner compares stdout, exit code, and diagnostic code. JIT is considered ready only when all results match.

## Build

- The CMake option `NPP_ENABLE_JIT` is `OFF` by default.
- When enabled, CMake finds `cargo`, builds the Rust adapter as a static library through `ExternalProject`, and links it into the separate `npp-jit` target or the main executable when requested.
- Without `cargo`, configuration still succeeds, but `--jit` reports `NX3001`: "JIT was not built."

## Risks

- Cranelift requires a Rust toolchain and crate downloads. This is a substantial dependency, but it is kept outside the main executable.
- extern-вызовы рантайма требуют стабильного C ABI и аккуратного владения `Value`.
- Deoptimization on a type-guard mismatch without a VM frame would cause `defer` behavior to diverge; the initial implementation deoptimizes only at function boundaries.

## Estimate

JIT scaffolding (C API + CLIF lowering + tiering) is estimated at approximately 1,000 lines of Rust/C++ and a separate CI job. Implementation requires an installed Rust toolchain.
