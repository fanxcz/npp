# N++ Handbook

The handbook is the long-form part of the documentation. It explains how to
use N++ in real projects: which execution mode to pick, how to run a program
without compiling it, how to embed the runtime in another application, how to
measure performance, and how to diagnose failures. The [language reference](../language/overview.md)
covers syntax and types; this handbook covers decisions and workflows.

## Start here

- [Promoting N++](promotion.md) — positioning, audiences, release hygiene and honest claims.
- [Why N++](why-npp.md) — what the language is for, where it sits relative to
  Lua, C++ and Rust, and what the project deliberately does not promise.
- [Migration from Lua](migration-from-lua.md) — mapping tables, functions,
  modules and error handling from Lua scripts to N++ modules.
- [Your first game](your-first-game.md) — a complete small game, from
  `npp new` to a release binary.
- [Quick start](../getting-started/quickstart.md) — install and run a program
  in a few minutes.

## Execution modes

N++ has five ways to run the same source. They share the parser and semantic
checks, so results are expected to match; the [golden contract](../semantics.md)
defines the cases that must agree.

| Chapter | What it explains |
|---|---|
| [Interpreter guide](interpreter-guide.md) | `npp run <file> --interp=tree`, debugging with the shared AST |
| [VM guide](vm-guide.md) | `npp run` on the stack VM, instruction budgets |
| [Backends](backends.md) | Choosing between LLVM, native, VM, tree and JIT |
| [JIT guide](jit-guide.md) | Optional Cranelift build and its small supported subset |
| [Backend support matrix](../backend-support-matrix.md) | Per-feature availability |

Compiled output uses either `--backend llvm` for the full language or
`--backend native` for a documented x86-64 subset. The native backend reports
`NX3001` for constructs outside that subset; see
[error codes](../error-codes.md).

## Embedding and integration

- [Embedding guide](embedding-guide.md) — the C API in
  `src/embed/npp_embed.h`: register, load, reload, call, instruction budgets.
- [C++ embedding](embedding-cpp.md) — RAII wrapper over the C API with
  exceptions, budgets, host functions and hot reload.
- [Accounting library](accounting.md) — integer-money ledger, chart of
  accounts, VAT, assets, FX and management statements.
- [Engine integration](engine-integration.md) — embedding game rules in raylib
  and Godot 4 hosts.
- [Tooling](tooling.md) — CLI commands, `npp.toml`, LSP and editor setup.
- [Deployment](deployment.md) — installers, checksum verification, shipping
  scripts with an application, version pinning.
- [Stdlib cookbook](stdlib-cookbook.md) — practical recipes built from the
  modules listed in the [standard library index](../std/index.md).

## Understanding the language

- [Memory and safety](memory-and-safety.md) — value semantics, slices, raw
  pointers, checked arithmetic and what is not guaranteed.
- [Errors and diagnostics](errors-and-diagnostics.md) — compiler and runtime
  failures, reading diagnostics, reproducible reports.
- [Performance](performance.md) — measurement, benchmark workflow, what is
  expensive and how to avoid it.
- [Testing](testing.md) — golden, parity, differential, fuzz and matrix
  targets, locally and in CI.
- [FAQ](faq.md) — direct answers to the questions that come up most often.
- [Glossary](glossary.md) — terms used across the compiler, runtime and tools.

## Deeper background

When the practical guides are not enough, the architecture pages describe how
things are implemented: [compiler pipeline](../architecture/compiler-pipeline.md),
[memory model](../architecture/memory-model.md),
[runtime design](../architecture/runtime-design.md),
[interpreter design](../interpreter-design.md),
[JIT design](../jit-design.md) and
[assembler design](../assembler-design.md).

## Reading conventions

Code blocks are tagged with the language they use: `npp` for source, `bash`
for POSIX shells, `powershell` for Windows, `c` for the embedding API and
`cmake` for build configuration. Commands assume a release build in `build/`
and a project directory created with `npp new`.

Released versions are listed under [release notes](../releases/v3.0.0.md).
The current version is 3.0.0.
