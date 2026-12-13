# JIT guide

N++ has an optional Cranelift JIT for `npp run`. It is not part of a default
build, and it does not compile whole programs. The VM recognises a small family
of two-argument integer functions and calls generated machine code instead of
interpreting their bytecode. This page describes the supported shapes, how to
enable the adapter, how to verify it, and where it still falls back to the VM.
The broader tiering design is recorded in [JIT design](../jit-design.md); most
of that document is a plan rather than shipped behaviour.

## What the JIT does in a run

Every execution mode shares the front end: lexer, parser, semantic analysis,
then an immutable `Program`. The JIT does not lower the AST directly.
`npp::vm::compile` turns the `Program` into bytecode first, and the JIT is
consulted from the VM's call instruction. That keeps one semantic path and one
bytecode representation for both the VM and the JIT.

While compiling a function, the VM records a `jit::BinaryOp` when all of these
hold:

- the function has exactly two parameters;
- the body has exactly one statement, a `return`;
- the returned expression is a binary operation on the two parameter variables
  in order;
- the operation is one of `+`, `-`, `*`, `/`, `==` or `<`.

At a call site, if the adapter is compiled in, the operation is recorded and
both arguments are `i64` values, the VM calls the generated function pointer
and pushes the result. Equality and less-than return a boolean, matching the
VM's `EqI` and `LtI` instructions. Division by zero still raises the VM's
`NX5001` diagnostic: the call site checks the divisor before entering generated
code, and the generated division uses a guarded branch so it cannot trap.
Everything else — other bodies, other types, other expressions — falls through
to the ordinary VM frame path.

```npp
fn add(a: i64, b: i64) -> i64 { return a + b }
fn sub(a: i64, b: i64) -> i64 { return a - b }
fn same(a: i64, b: i64) -> bool { return a == b }

fn main() {
    print(add(20, 22))
    print(sub(20, 22))
    print(same(3, 3))
}
```

`tests/jit_binary.npp` covers all six operations and is the quickest manual
check that the widened subset works.

There is no JIT lowering for strings, structs, arrays, slices, floats,
`match`, `defer`, generics, local variables, loops, or calls between functions.
`src/compiler/jit/jit.cpp` exposes `available()` and `binary(op)`; `add()` is
kept as a thin wrapper over `binary(Add)`. The Rust adapter exports
`npp_jit_compile_binary(op)` and keeps the original `npp_jit_compile_add()`
entry point for older callers. Passing `--jit` to `npp run` selects VM mode and
enables this hook; it does not switch the whole program to compiled code.

## Building with the adapter

`NPP_ENABLE_JIT` is `OFF` by default. No preset in `CMakePresets.json` turns it
on, so pass the option explicitly in a separate build tree.

```bash
cmake -S . -B build-jit -G Ninja -DNPP_ENABLE_JIT=ON -DNPP_BUILD_TESTS=ON
cmake --build build-jit --parallel 2
ctest --test-dir build-jit -R 'npp_(jit_binary|jit_golden|vm_golden|interp_golden)' --output-on-failure
```

With the option on, CMake requires `cargo` at configure time and builds
`jit/Cargo.toml` into a release static library (`npp_jit.lib` on Windows,
`libnpp_jit.a` elsewhere) before linking `npp`. Windows builds also link
`ntdll`. The source is compiled with `NPP_ENABLE_JIT=1`, which is what makes
`jit::available()` return true. A default build never looks for Rust at all.
If `cargo` is missing, configure fails instead of silently producing a
JIT-disabled binary. Keep the ordinary `build` tree for day-to-day work and
reserve a JIT tree for adapter testing.

The design document describes `--no-jit` and `--profile=game` as ways to
override or tune tiering. The current command-line parser accepts neither; an
unknown option is reported as an error. Do not put those flags in scripts
against this version.

## Running and verification

```bash
./build-jit/npp run tests/jit_binary.npp --jit
./build-jit/npp run tests/jit_binary.npp --vm          # same program, no JIT hook
./build-jit/npp run tests/jit_add.npp --jit            # prints 42
```

If a binary was built without the option, `--jit` fails with a plain
`[backend-unsupported]` error saying to configure with `-DNPP_ENABLE_JIT=ON`.
It does not produce an `NX####` diagnostic, because the failure is about the
tool build rather than the source program.

The JIT tests are:

| Test | What it checks |
|---|---|
| `npp_jit_binary` | VM and JIT print the same six values for all supported operations |
| `npp_jit_golden` | Every golden case still behaves the same under `--jit` |
| `npp_all_npp_matrix`, `npp_mode_fuzz` | JIT leg is added only in a JIT-enabled build tree |

```bash
ctest --test-dir build-jit -R npp_jit_binary --output-on-failure
ctest --test-dir build-jit -R npp_jit_golden --output-on-failure
ctest --test-dir build-jit -R npp_all_npp_matrix --output-on-failure
ctest --test-dir build-jit -R npp_mode_fuzz --output-on-failure
```

`tests/jit_golden.cmake` runs the golden contract through `npp run ... --jit`
and compares stdout and exit code. Most golden cases are not a supported JIT
shape, so that test mainly proves the hook does not disturb VM behaviour; the
binary test is the one that exercises generated code. Broader parity between
compiled backends is covered by the [backend matrix](../backend-support-matrix.md)
and the [testing overview](../development/testing.md).

## Tiering and deopt: direction, not shipped behavior

The design proposes a per-function call counter, compilation after a threshold,
a `JITModule` registry, and type-guard deopt back to the VM. None of that
machinery exists today. What exists is a shape check at bytecode compile time
and a generated function at call time. Treat the tiering description as a plan
for future work and do not rely on warm-up effects or deopt semantics.

## When not to use it

- Default and release builds. The Rust toolchain and crate downloads buy
  nothing for programs that never call a supported shape.
- Programs whose hot code uses strings, aggregates, floats, slices, `match`,
  loops or local variables. Those stay in the VM.
- Reproducible or minimal builds. A JIT-enabled compiler is a different
  artifact with a separate dependency chain.
- Debugging sessions. There is no source-level debugger for generated code;
  see [debugging](../development/debugging.md) for supported workflows.
- Embedding. The `npp_embed` target uses the VM and does not expose the JIT
  through its C API.

## CI status

`.github/workflows/jit.yml` builds the adapter on Linux, runs the JIT and golden
tests and checks `tests/jit_add.npp`. Treat that job as the green signal for
the adapter. The stock build, quality, SDL and no-LLVM workflows do not enable
`NPP_ENABLE_JIT` and are unaffected by Rust or Cranelift. There is still no
meaningful JIT benchmark sample; see [benchmarks](../benchmarks.md).
