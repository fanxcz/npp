# Backends

N++ has one front end and five ways to execute a program: two compiled backends, two interpreted modes, and an optional JIT assist. Choosing between them is mostly a trade between language coverage, external toolchain requirements, and speed. This page gives a decision matrix, explains where the capabilities diverge, and describes the output-parity contract that keeps the modes honest. The detailed evidence lives in the [backend support matrix](../backend-support-matrix.md) and the [backend explainer](../tooling/backend-explainer.md).

## Decision matrix

| Mode | How you select it | Produces | Needs an external compiler | Scope | Typical use |
| --- | --- | --- | --- | --- | --- |
| LLVM | `--backend llvm`, or the fallback from `auto` | Native executable via LLVM IR and a C++ toolchain | Yes: `clang++` on `PATH`, `NPP_CXX`, or a bundled wrapper | Full documented language | Anything outside the native subset; other targets |
| Builtin native | `--backend native`, or `auto` when the program fits | PE32+ (Windows) or ELF64 (Linux) machine code | No | Documented x86-64 subset | Tools and small apps that must build without developer tools |
| Tree interpreter | `npp run file.npp --interp=tree` | No artifact; walks the AST | No | Interpreter builtin set plus host functions | Hot reload, embedding, debugging semantic differences |
| Stack VM | `npp run file.npp --vm` (default `run` path in the source) | No artifact; executes bytecode | No | Same source language, narrower builtin set than compiled modes | Default interpreted run and a base for JIT |
| JIT | `npp run file.npp --jit` on a JIT-enabled build | VM execution with one compiled `i64` add helper | Build-time Rust/Cranelift only | Tiny `fn add(a: i64, b: i64) -> i64 { a + b }` shape | Experiments with the adapter; not production work |

`--backend auto` is the default and prefers the builtin native backend when the source fits, otherwise it falls back to LLVM. `npp explain-backend file.npp` prints how that decision is made, and `npp targets` lists target names; a listed LLVM target is not necessarily emitted by the builtin backend. The native emitter covers `x86_64-windows` and `x86_64-linux`; macOS, AArch64, WebAssembly, and Android remain LLVM questions. `npp doctor` reports the toolchain state.

The three execution flags are parsed by the driver even though the top-level `npp --help` text does not list them. They are used throughout the test suite, so they are real commands, just not presented as part of the normal build workflow.

## Capability differences

| Construct | LLVM | Builtin native | Tree / VM |
| --- | --- | --- | --- |
| Generic function templates | Monomorphized calls | Templates rejected with `NX3001`; specializations may compile | Analyzer produces concrete functions before execution |
| `mut []T` | Supported for the lexical exclusive-borrow subset | Rejected | No exclusive-borrow enforcement |
| `match` over non-enum values and range patterns | Supported | Rejected | Not implemented in the walkers |
| `defer`, `extern`, direct `json_*` builtins | Supported | Rejected or lowered to pure-N++ helpers | `defer` runs in the interpreter and VM; FFI is host-registered |
| Stdlib `net`, `db`, `shell`, `audio2d`, `engine2d`, `sprite2d`, `ui`, `camera2d`, `tilemap_render` | Supported | LLVM-only | Availability depends on registered host functions |
| Strings, arrays, structs, enums with payload, read-only slices | Supported | Supported in the documented subset | Supported through tagged `Value` objects |

The native path is a direct emitter with a v0 subset, not a reduced compiler. It supports fixed-width integers with wrap arithmetic and unsigned operations, `f32` through scalar-single SSE, arrays, structs, enums with payload, read-only slices, recursion, loops, and a long list of builtins. Its arena grows to 64 MiB and exhaustion is reported as an error rather than undefined behavior. Everything outside the subset fails with a reason naming the construct, for example `outside the builtin native v0 subset`. The tree walker and VM share the analyzer but implement only a small builtin set directly: printing, integer/string conversion, length, character count, byte access, and slicing. Calls the walkers cannot resolve end as `NX5000` runtime failures. That is a practical difference from the compiled paths, where the standard library and builtins are linked into the generated program.

JIT coverage is smaller than all of the above. It annotates one function shape in the VM bytecode and calls a generated function for it; there is no general CLIF lowering in the shipped code. The [JIT guide](jit-guide.md) explains the build and its limits.

## The output-parity contract

[Semantics](../semantics.md) is the working contract: for programs in `tests/golden/`, the compiler, LLVM path, tree walker, VM, and JIT must agree. `tests/golden/cases.cmake` lists twelve cases covering wraparound, constant division by zero, `defer` order, argument order, float formatting, strings, struct copying, slice reads, constant out-of-bounds indexing, pointer out-parameters, generics, and enum matching. Each case declares expected lines plus exit code, or an expected diagnostic substring for check-mode cases.

```bash
ctest --test-dir build -R 'npp_(golden|interp_golden|vm_golden)' --output-on-failure
ctest --test-dir build -R 'npp_(backend_parity|differential_smoke|native_parity)' --output-on-failure
```

`tests/backend_parity.cmake` and `tests/differential/run.cmake` build each program named in `tests/parity_programs.cmake` with both `--backend native` and `--backend llvm`, run both executables, and compare normalized stdout and exit code. `tests/native_parity.cmake` imports every `stdlib/*.npp` module under both backends and writes `stdlib-parity-report.txt`, with an expected native list that must not regress. JIT golden coverage is registered only in a JIT-enabled build; see the [testing map](../development/testing.md) for the full test inventory.

Parity is about observable results, not identical machine code. A mismatch is treated as a bug in the deviating mode, not added to a known-failure list.

## Error codes you will see

| Code | Stage | Meaning in backend selection |
| --- | --- | --- |
| `NX1001` | Frontend | Syntax error; no backend is reached |
| `NX2001` | Semantic | Type, name, borrow, or exhaustiveness error |
| `NX3001` | Backend capability | Valid N++ construct unsupported by the selected backend |
| `NX5000`–`NX5005` | Runtime | Unknown function, division by zero, bounds, use-after-free, budget, arena exhaustion |
| `NX9001` / `NX9002` | Lint | Trailing whitespace or `TODO`/`FIXME` markers |

`npp check file.npp --backend native` reports capability failures without invoking Clang or LLVM; `npp build --backend native` reports the same code with the emitter's precise reason. For the complete list and typical fixes, read [error codes](../error-codes.md). A JIT build failure is different: it is a plain `[backend-unsupported]` message from the driver, not an `NX` diagnostic.

## Embedding implications

The embedding API in [embedding](../embedding.md) links `npp_embed`, which uses the interpreter and does not pull in LLVM. A host registers allowed native functions, sets an instruction budget, owns the arena limit, and can reload a program while restoring matching global slots. Time and randomness are host-provided, so the same input gives the same output. This makes the tree path the natural choice for scripted game logic, while compiled backends are better for standalone executables. There is no public embedding entry point for the JIT or for loading a natively emitted image as a library.

## Command reference

```bash
npp check app.npp --backend native        # subset check, no compiler invoked
npp build app.npp -o app --backend native # PE32+ or ELF64, no toolchain
npp build app.npp -o app --backend llvm   # full language, needs a C++ toolchain
npp run app.npp --interp=tree             # AST walker
npp run app.npp --vm                      # bytecode VM
npp run app.npp --jit                     # VM plus JIT hook, if built
npp explain-backend app.npp               # why auto chose a backend
npp targets                               # available target triples
```

Start with `auto`. Force `native` when toolchain-free builds matter and `check --backend native` passes. Force `llvm` when you need generics, mutable slices, range patterns, or LLVM-only stdlib modules. Use the interpreted modes when you need host control over execution rather than a standalone binary.


## EasyASM backend

`--backend easyasm` selects an experimental Linux x86-64 backend. It lowers a
checked N++ AST into a scalar IR, assigns virtual values with linear-scan
allocation, spills to stack slots, follows the System V AMD64 integer calling
convention for up to six arguments, and emits an ELF64 object through EasyASM.
It supports integer/bool/string scalars, basic arithmetic and comparisons,
internal calls, if/while/range-for control flow, and integer/bool/string
printing. Floats, aggregates, arbitrary pointer operations, division/remainder,
shifts, external calls and full standard-library coverage remain unsupported.
The Native and LLVM backends remain the supported general-purpose choices.
