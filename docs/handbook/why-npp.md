# Why N++

N++ is a statically typed language for native tools, desktop programs and 2D game prototypes. It grew out of a wish for a scripting language that could replace Lua inside a game without giving up type checks or a direct path to machine code. Source files use `.npp`, the compiler is written in C++20, and the `npp` command checks, runs, builds and formats projects. This page explains where the language fits today and which execution mode fits which job.

## Design goals

The first goal is to catch ordinary mistakes before a program runs. Types, binding mutability, `match` exhaustiveness and array bounds that can be resolved at compile time are checked in the frontend. A function has named, typed parameters and an explicit `return`; there are no implicit conversions between numeric widths. The same analysis feeds every execution mode, so a type error is reported the same way whether you planned to interpret or compile the file.

The second goal is to ship without a large runtime. Programs can use the built-in x86-64 backend, which writes a Windows PE or Linux ELF file directly and needs no external C++ compiler. Larger programs use the LLVM path, which lowers the full language through LLVM IR and links with a configured Clang-compatible toolchain. Neither path includes a garbage collector: memory comes from an arena and explicit allocation helpers, so there is no hidden collection pause in a frame loop.

The third goal is one language for game code and the tools around it. The repository contains a CLI template, an app template, a game template, a language server, a formatter and a small set of standard library wrappers. Game code can share structs and helper functions with an editor script or a build tool instead of living in a separate scripting language.

This is not a claim of Rust-style safety. N++ has a conservative lexical check for `mut []T` borrows on the LLVM path and a rule that `&x` needs mutable storage, but raw pointers, FFI and arena lifetime are the programmer's responsibility. See [types](../language/types.md) and [defined behavior](../semantics.md) for the exact contract.

## Where it sits

| Language | Typical role | What N++ offers instead |
|---|---|---|
| Lua | Embedded game scripting, dynamic tables, fast startup | Static types, structs and fixed arrays; embeddable through a small C API |
| C++ | Engine and native performance code | Comparable native output for a documented subset, simpler project model, no header/build-system layer of its own |
| Rust | Systems code with ownership and memory-safety guarantees | Simpler language and a direct machine-code backend, but no ownership or complete borrow checker |
| N++ | Tools, small desktop apps, 2D prototypes, embedded game rules | One frontend shared by interpreter, VM, JIT and compiled backends |

If a project needs guaranteed memory safety, a large package registry, closures, generic containers or a production game engine, N++ is not there yet. If it needs a small typed language that can be embedded in a host and also compiled to a standalone executable, it is a reasonable fit. The [backend matrix](../backend-support-matrix.md) records which constructs each code generator accepts.

## Execution modes

| Mode | Command | Use it for |
|---|---|---|
| Stack VM | `npp run file.npp` (default), or `npp run file.npp --vm` | Fast edit-run cycles, no toolchain needed |
| Tree interpreter | `npp run file.npp --interp=tree` | Debugging, step-by-step reasoning, embedding through the C API |
| Native compiler | `npp build file.npp --backend native` | Small x86-64 Linux/Windows programs inside the documented subset |
| LLVM compiler | `npp build file.npp --backend llvm` | The full language, graphics modules, lists, generics and distribution builds |
| Cranelift JIT | `npp run file.npp --jit` | Experiments only; it currently covers a tiny function shape |

The native backend rejects unsupported constructs with `NX3001`. Run `npp check file.npp --backend native` before building if you intend to use it. The JIT is not part of a default build: it needs `NPP_ENABLE_JIT=ON` and a Rust toolchain, and the current VM only marks a two-parameter `i64` function whose body is a single `return a + b` as JIT-eligible. Do not plan a game around it.

```bash
npp check src/main.npp
npp explain-backend src/main.npp
npp run src/main.npp
npp run src/main.npp --interp=tree
npp build src/main.npp -o tool --backend native
npp build src/main.npp -o tool --backend llvm --release
```

`--backend` does not change which frontend runs: lexer, parser and semantic analysis happen first in every case. It only selects code generation for `build` and `compile` runs. Because `run` uses the VM by default, passing `--backend` to `npp run` alone does not compile anything; add `--compile` if you want a compiled run. In interpreted and VM runs the backend flag is accepted but the bytecode or AST executor is used.

## Non-goals and current limits

The 2D libraries are helpers on top of the runtime, not a full engine. Tilemaps are fixed grids with no editor or Tiled importer, physics is axis-separated grid movement rather than a rigid-body world, and audio depends on optional host libraries. A window loop does not exit by itself: it must test `gfx_should_close()` or `engine2d_should_close()` each frame and call the shutdown function on the way out.

```npp
import std.engine2d

fn main() {
    if !engine2d_init(640, 480, "Loop") { return }
    while !engine2d_should_close() && !engine2d_key_down("ESC") {
        engine2d_begin_frame(0.05, 0.06, 0.09, 1.0)
        engine2d_end_frame()
    }
    engine2d_shutdown()
}
```

Other limits matter when choosing a design. There are no closures or function values, no generic `Option<T>` or `Result<T, E>`, no exception syntax, and no hosted package registry. `defer` runs on the LLVM path but the native backend reports it as unsupported. FFI is a single `extern "C"` declaration form with no variadics or layout attributes. The [mode matrix](../mode-matrix.md) shows which repository examples actually finish, merely start a window, or only pass a check.

## A practical workflow

Start with a template, keep the entry point small, and check before running. Formatting, linting and project tests are part of the same loop as compilation.

```bash
npp new MyTool --template cli
cd MyTool
npp check
npp fmt --check --all
npp lint
npp run
npp build --release
```

For a game, begin with primitive drawing and one input state variable, then add modules one at a time. Keep assets beside the executable or pass a path relative to the working directory; the CLI does not copy arbitrary custom resources for you. When a program behaves differently in two modes, reduce it to a small golden-style case and compare stdout, exit code and diagnostic code rather than guessing from timing.

The embedded path uses the same frontend but a different lifecycle from the CLI. A host creates a VM, loads source, registers native functions, calls named functions and frees the VM. See [embedding](../embedding.md) for that API and the [quick start](../getting-started/quickstart.md) for the first console program.
