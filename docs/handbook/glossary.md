# Glossary

Terms used across the N++ repository, grouped by where they appear. Definitions describe the current source tree. Links lead to exact behavior and limits.

## Language terms

- **`.npp`** — File extension for N++ source; `npp` treats a first argument with this extension as a source file to run.
- **`let` / `mut`** — Binding forms. A plain `let` binding is immutable; `mut` permits later assignment, subject to semantic checks.
- **`fn main()`** — Program entry point. It may return nothing or an `i64` exit code; see [functions](../language/functions.md).
- **`i64`** — Default signed 64-bit integer. Fixed-width aliases such as `i8`, `u32` and `f32` are separate types; see [types](../language/types.md).
- **`f64` / `f32`** — IEEE-754 floating-point types with round-to-nearest-even and no fast-math; see [defined behavior](../language/semantics.md).
- **`string`** — Immutable UTF-8 byte string. Most length and index helpers count bytes, not displayed characters.
- **Fixed array** — `[T; n]` type with compile-time length and bounds-checked indexing.
- **Read-only slice `[]T`** — Non-owning `{data, len}` view of an array or another slice; it cannot extend the source lifetime.
- **Mutable slice `mut []T`** — Exclusive-borrow view supported on the LLVM path for a documented lexical subset; rejected by the built-in emitter.
- **Struct** — Named aggregate with fields and value-like copy behavior on assignment; no user-defined generic structs yet.
- **Enum variant** — Named case of an enum, optionally carrying one supported scalar payload.
- **Payload** — Value attached to an enum variant, such as `Ok(i64)` or `Err(string)`; nested aggregates are not supported.
- **`match`** — Pattern-selection construct over booleans and enums with variant patterns, guards and catch-all arms; see [control flow](../language/control-flow.md).
- **Exhaustiveness** — Requirement that every enum variant is covered by `match`; missing cases are semantic errors.
- **`defer`** — Scheduled `void` cleanup call. On LLVM it runs in LIFO order on scope exit and return; the native emitter rejects it.
- **`?` propagation** — Operator that unwraps a matching success variant or returns the failure enum from a function of the same enum type.
- **`Option`** — Concrete enum from `std.option` holding an `i64` payload; not generic `Option<T>`.
- **`Result`** — Concrete enum from `std.result` holding an `i64` success or a string error; not generic `Result<T, E>`.
- **Generic function template** — LLVM-path function with type parameters, lowered per call site; see [generics](../language/generics.md).
- **Monomorphization** — Creation of a concrete function specialization from a generic template before code generation.
- **`extern "C"`** — Minimal external function declaration. It supplies a signature, not an implementation or linker configuration; see [FFI](../language/ffi.md).
- **`unsafe` block** — Parsed syntax with no enforcement effect today; not evidence that pointer code is checked.
- **`import`** — Loads a standard module such as `std.fs` or a local source file; see [modules](../language/modules.md).
- **Checked builtin** — Function such as `file_read_checked` that returns a boolean and writes through an out parameter instead of using an ambiguous sentinel.

## Compiler terms

- **Lexer** — Frontend stage that turns source characters into tokens; lexical failures use `NX1000`.
- **Parser** — Frontend stage that builds the AST from tokens; syntax failures use `NX1001`.
- **AST** — Abstract syntax tree, the analyzed program representation retained with source spans for diagnostics.
- **Semantic analyzer** — Stage that checks names, types, mutability, exhaustiveness and limited pointer or allocation rules; see [compiler pipeline](../architecture/compiler-pipeline.md).
- **Backend** — Code-generation stage selected with `--backend auto`, `native` or `llvm`.
- **Built-in native backend** — Direct x86-64 Windows and Linux machine-code emitter that needs no external compiler; see [native backend](../tooling/native-backend.md).
- **LLVM backend** — Path that emits LLVM IR and uses a Clang-compatible toolchain for native linking.
- **`--backend auto`** — Default selection: use the built-in emitter when supported, otherwise LLVM.
- **Target triple** — Name such as `x86_64-linux` passed with `--target`; see [targets](../build/targets.md).
- **IR** — Intermediate representation. LLVM IR is emitted with `--emit-ir`; the interpreter design also uses bytecode as a shared IR.
- **Lowering** — Translation of a construct into a simpler form, for example `json_*` builtins to pure-N++ helpers on the native backend.
- **`NX` diagnostic** — Stable code with a numeric range identifying the pipeline stage; see [error codes](../error-codes.md).
- **`NX3001`** — Backend capability error. The source may be valid N++ but unsupported by the selected backend.
- **Arena** — Region from which strings or aggregate blocks are allocated and released together.
- **Bounds check** — Runtime or compile-time check preventing array and slice indexes from reading outside storage.
- **Golden test** — Shared contract comparing stdout, exit code and diagnostic code across execution modes; see [testing](../development/testing.md).

## Runtime terms

- **Runtime** — C++ support library linked into generated programs, providing strings, I/O, math, memory and optional platform services; see [runtime overview](../runtime/overview.md).
- **Host library** — External library such as SDL2 or SQLite that affects runtime features when present.
- **`mem_alloc` / `mem_free`** — Low-level managed allocation and release builtins wrapped by [std.memory](../std/memory.md).
- **Managed allocator** — Runtime allocator that registers blocks for bounds-checked helper operations.
- **Conservative collector** — Per-thread tracing collector for managed allocations; it is not a borrow checker or a safety guarantee.
- **`time_ms`** — Monotonic millisecond clock builtin; only differences are meaningful.
- **`random_i64`** — Non-cryptographic random builtin used by [std.random](../std/random.md).
- **SDL2** — Optional host library behind graphics, window, input and audio runtime features.
- **ECS** — Entity-component-system helpers in the runtime layer; see [ECS](../runtime/ecs.md).
- **Tilemap** — Bounded grid data structure used by 2D helpers; see [std.tilemap](../std/tilemap.md).
- **`physics2d`** — Lightweight platformer math module, not a rigid-body solver; see [std.physics2d](../std/physics2d.md).
- **`collision2d`** — AABB, circle and tilemap collision helpers; see [std.collision2d](../std/collision2d.md).
- **`http_get`** — Builtin that invokes the host `curl` executable for a GET request; see [std.net](../std/net.md).
- **SQLite** — Database engine loaded dynamically by the runtime for `db_open` and `db_exec`; see [std.db](../std/db.md).
- **`capture_output_argv`** — LLVM-only builtin that executes an argv vector without a shell, avoiding metacharacter injection; see [std.os](../std/os.md).

## Tooling terms

- **CLI** — The `npp` executable and its commands; see [commands](../tooling/commands.md).
- **REPL** — Interactive shell started by `npp` or `npp repl`, with persistent history and meta commands such as `:vars`.
- **LSP** — stdio JSON-RPC language server launched with `npp lsp`; see [LSP setup](../tooling/lsp.md).
- **JSON-RPC** — Message format used by the language server with `Content-Length` framing.
- **Completion** — LSP feature suggesting keywords, builtins, struct fields and enum variants.
- **Hover** — LSP feature returning built-in documentation or parsed declarations for the symbol under the cursor.
- **Workspace index** — Cached lexical index of project `.npp` files used for navigation and workspace-wide search.
- **Quick fix** — Code action offered for close field names and uniquely matching variable or parameter names.
- **Formatter** — `npp fmt`, a conservative whitespace and indentation tool with token verification; see [formatter](../tooling/fmt.md).
- **Linter** — `npp lint`, which runs two line checks plus parsing and semantic analysis; see [linter](../tooling/lint.md).
- **`npp doc`** — Generator that writes `docs/API.md` and `docs/API.html` from `///` comments in the entry file.
- **`npp bench`** — Command that repeats a compiled program and reports average, minimum, median and maximum time.
- **`npp doctor`** — Environment report, with `--json` for scripts.
- **CTest** — CMake test driver used for compiler, backend, LSP and runtime checks; see [testing](../development/testing.md).
- **CMake preset** — Named configure/build setting from `CMakePresets.json`; presets require CMake 3.25 or newer.
- **`npp.toml`** — Project manifest containing package metadata, build entry, artifact, target and local dependencies; see [project structure](../getting-started/project-structure.md).
The most common tooling entry points are:

```bash
npp doctor --json
npp check src/main.npp --backend native
npp lsp
```

## Packaging terms

- **Release** — Published set of platform assets attached to a version tag; see [versioning](../versioning.md).
- **`v*` tag** — Push event that triggers `.github/workflows/release.yml`.
- **Archive** — Portable `tar.gz` or `zip` containing `bin/npp` and `share/npp/`.
- **`.sha256` sidecar** — Adjacent file with the SHA-256 digest of a release asset; see [reproducible builds](../reproducible-builds.md).
- **NSIS installer** — Windows installer that writes to `%LOCALAPPDATA%\Programs\N++`, updates user `PATH` and registers `.npp` files.
- **`install.sh` / `install.ps1`** — Scripts that download, verify, extract and report `PATH` changes; see [installation](../getting-started/installation.md).
- **`NPP_VERSION`** — Environment variable that pins the release tag used by the install scripts.
- **`NPP_PREFIX`** — Environment variable that selects the install root.
- **`PATH`** — Shell search path that must include the installed `bin` directory before `npp` resolves.
- **`share/npp`** — Installed tree holding runtime files, standard library, templates and assets.
- **Project template** — Starter project copied by `npp new`; see [templates](../templates/index.md).
- **`.nxpkg`** — ZIP-formatted local package archive produced by `npp pkg publish`.
- **`vendor/`** — Directory where `npp pkg add` copies a local source package.
- **`npp.lock`** — Lockfile recording dependency versions and SHA-256 checks; see [using packages](../packages/using.md).
- **`npp pkg verify`** — Command that checks vendored package contents against recorded hashes.
- **Static site** — HTML generated from `README.md` and `docs/` by `scripts/build_site.py`.
- **GitHub Pages** — Hosting used at `https://fanxcz.github.io/nplusplus/`; `.github/workflows/site.yml` publishes it from `main`.
- **`build_site.py`** — Dependency-free Python script that renders headings, tables, lists and fenced code blocks.
- **MIT license** — Repository license requiring the copyright and permission notice in distributed copies.
- **Release notes** — Version-specific documents such as [2.0.4](../releases/v2.0.4.md) describing changes and compatibility.
