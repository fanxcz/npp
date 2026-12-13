# Interpreter Guide

The tree interpreter executes the analyzed syntax tree directly. It is the mode used by the embedding API and the one to reach for when you want to understand a wrong answer without involving a code generator. It is not the default for `npp run`; the CLI uses the stack VM unless you ask for the interpreter explicitly. This guide covers the flags, the shared semantics, the golden tests, a debugging workflow and the performance you should expect.

## Running the interpreter

Use `--interp=tree` or the shorter `--interp`. Both set the same flag in the driver and turn off the VM for that run.

```bash
npp check src/main.npp
npp run src/main.npp --interp=tree
npp run src/main.npp --interp
```

A plain `npp run src/main.npp` uses the VM, so forgetting the flag is a common source of confusing comparisons. In interpreter mode `--backend` is parsed but ignored: there is no LLVM IR and no native executable. The driver accepts `--compile` to leave interpreted modes and compile a program when you want to compare with generated code.

There is also a REPL path. `npp repl` builds and runs a small program for each entry, while `npp repl --interp` replays accumulated declarations and statements through the tree interpreter. The REPL is an expression shell, not a replacement for running a `.npp` file; its state replay rules are limited and are documented in the [command reference](../tooling/commands.md).

## What it shares with the compiler

All modes use the same frontend: lexer, parser, semantic analyzer and an immutable `Program`. A type error is therefore reported before either the interpreter or a backend starts. The interpreter walks the same statements and expressions that code generation consumes, including `if`/`else`, `while`, range and array `for`, `break`, `continue`, `return`, `match`, structs, enums with payloads, slices, pointers and `defer`.

Values are tagged records. Integers, floats, booleans and strings are direct values; structs and arrays are copied recursively on assignment and on function calls, while strings are immutable and shared. A pointer is a reference to a slot in a frame, and returning a pointer to a local is rejected by the same analysis rule the compiler uses. Slices are non-owning views. `defer` calls are collected when a function is entered and run in reverse order on normal exit, `return`, `break`, `continue` and internal error paths. The common contract is written down in [defined behavior](../semantics.md) and [interpreter design](../interpreter-design.md).

The interpreter does not implement closures or function values, and it will not grow that capability without a syntax change. Unknown functions fail at runtime with `NX5000` unless they are user functions or were supplied by a host. The built-in set it implements directly is small: `print`, `str_i64`, `str_f64`, `str_bool`, `to_i64`, `to_f64`, `len`, and the string helpers `string.chars`, `string.byte_at` and `string.slice`. A graphics program needs the compiled LLVM path; the interpreter gets other builtins from the embedding host through the native-function table described in [embedding](../embedding.md).

## The golden contract

`tests/golden/` is the shared behavioral contract. Each case is a small `.npp` file plus expected stdout, exit code and, for compile-error cases, a diagnostic code. The compiled runner builds each case with the native and LLVM backends and compares the executable output. `tests/interp_golden.cmake` runs the same cases with `npp run <file> --interp`, and `tests/vm_golden.cmake` runs them with `--vm`. The results are registered as CTest tests such as `npp_interp_golden` and `npp_vm_golden`.

The current cases cover integer wraparound, constant division by zero, deferred call order, left-to-right argument evaluation, float formatting, string lengths and slices, struct copy semantics, slice reads, array bounds, pointer output parameters, generics and enum matching. When the modes disagree, the fix goes into the mode, not into an exclusion list.

That contract is useful when debugging. If a program prints the wrong value, reduce it to a case with a few functions and one expected line, then run it in each mode. A difference in output points at execution semantics; a difference in a compile-time diagnostic points at the frontend. Diagnostics carry a stable `NX####` code, file, line and column, and process exit status 2 signals an error.

## A debugging workflow

Start with `npp check`. It runs the frontend and reports type and backend-capability problems without executing anything. Then run the tree interpreter and compare with the VM and a compiled build.

```bash
npp check src/main.npp
npp run src/main.npp --interp=tree
npp run src/main.npp --vm
npp run src/main.npp --compile --backend llvm
```

Insert `print` calls at the boundaries where a value changes. Because arguments are evaluated left to right, a small case can show which helper runs first. If the script is embedded, register a host `log` function and call it from the problematic branch; the host can print additional state that the script cannot see. Keep the case under source control with its expected output so it can join the golden suite after the fix.

For a compile error, run `npp check --backend native` if you plan to use the built-in backend. It will report `NX3001` for constructs outside that subset, such as `extern`, `defer` or graphics-dependent library modules, without invoking Clang or LLVM. That is different from a tree interpreter failure and should not be treated as one.

## Runtime errors and limits

The documented runtime code range is `NX5000` to `NX5005`: general failure, division by zero, out-of-bounds array or slice access, use of a freed block, instruction budget exceeded and arena exhaustion. The executor used by the CLI and the embed API currently emits `NX5000`, `NX5001`, `NX5002` and `NX5004`; `NX5003` and `NX5005` come from the design contract, not from a path the public header exposes. A failure message includes the source span when the executor has one.

The CLI run does not set an instruction budget by default. The embedding API does: `npp_embed_set_budget(vm, steps)` counts evaluated expressions and statements and raises `NX5004` when the count is exceeded. The public header has no arena-limit setting, and there is no CLI flag for either limit, so a runaway loop under `npp run <file> --interp=tree` must be stopped by the user.

The design uses a bump-allocated arena with no garbage collector. Values are copied where the language requires value semantics, and strings and frames live until the run ends. That keeps frame times predictable, but it is not ownership checking and it does not make raw pointers or FFI safe.

## Performance expectations

The tree interpreter re-evaluates the AST for every statement and expression, allocates frames for calls and performs recursive value copies. It is intended for short runs, debugging and embedded scripts where call volume is modest. The repository's benchmark page records a 200,000-iteration loop at about 193 ms in the tree interpreter versus about 57 ms in the VM on one local x64 machine, roughly a 3.4x difference including process startup. SDL graphics and input were not part of that measurement.

Use the interpreter while you are changing behavior, then measure the VM or a compiled build before deciding that a slow path matters. If a script runs every frame inside a game, keep the hot arithmetic in the host program or compile the program with `--backend llvm` and reserve embedded scripts for rules and configuration. The [benchmark notes](../benchmarks.md) explain how the numbers were taken, and the [mode matrix](../mode-matrix.md) records which examples finish in each mode and which only start a window.
