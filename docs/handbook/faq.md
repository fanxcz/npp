# Frequently Asked Questions

Short answers to questions that come up when using the N++ compiler, its libraries and its packaging. Answers describe the current source tree; planned work is labeled as such. Links point to fuller documents.

## Language

### What is N++?

N++ is a statically typed language for native applications, command-line tools and game prototypes. Types, mutability and `match` exhaustiveness are checked before code generation. Rust-style ownership and memory safety are not provided.

### What file extension and command do I use?

Source uses `.npp`. The `npp` executable handles checks, builds, formatting, tests, packages and the REPL; `npp --help` lists commands. Bare `npp` starts the shell.

### Does N++ have generic types?

Generic function templates exist on the LLVM path and are monomorphized at each call. There are no generic structs, generic enums, `Option<T>` or `Result<T, E>`. The built-in native backend rejects templates; see [generics](../language/generics.md) and the [backend matrix](../backend-support-matrix.md).

### Are closures or function values available?

No. The language has named functions and direct calls, but no function values, callbacks as values, or closure lowering. Those appear only as long-term roadmap items, not as implemented syntax.

### Is there exception handling?

No `try` or `catch` syntax exists. Use documented status codes, checked reads, concrete payload enums and `Option`/`Result` helpers. The conventions vary by API, so read the relevant module page; see [error handling](../language/error-handling.md).

### Can `?` be used in any function?

No. On the LLVM backend, `?` unwraps a matching `Some(T)/None` or `Ok(T)/Err` enum only when the enclosing function returns that same enum type. Cross-enum propagation is not implemented.

## Backends and modes

### What backends are available?

`--backend native` emits x86-64 Windows or Linux machine code directly, with no external compiler. `--backend llvm` generates LLVM IR and links through a configured C++ toolchain. `--backend auto`, the default, chooses between them. See [backend tooling](../tooling/backend-explainer.md).

### How do I know whether a program fits the native subset?

Run `npp check src/main.npp --backend native`. Unsupported constructs report `NX3001` without invoking Clang. `npp explain-backend file.npp` shows how automatic selection decides. The [backend support matrix](../backend-support-matrix.md) records verified constructs and modules.

### Which standard library modules require LLVM?

As of the current parity report, `net`, `db`, `shell`, `engine2d`, `sprite2d`, `ui`, `camera2d`, `tilemap_render` and `audio2d` depend on host libraries or builtins the direct emitter does not implement. The [2.0.4 notes](../releases/v2.0.4.md) list the native-safe set.

### Can I cross-compile to macOS, ARM64, Android or WebAssembly?

`npp targets` prints recognized names, but the built-in emitter covers only x86-64 Linux and Windows. Other targets need LLVM with a compatible compiler, sysroot and linker; see [cross-compilation](../build/cross-compilation.md).

### What do `yes`, `start`, `build`, `check` and `no` mean in the mode matrix?

`yes` means the example builds and runs with matching output. `start` means it opened without crashing but waits for input. `build` means compilation succeeded only. `check` means semantic checking only. `no` means unsupported. See [example modes](../mode-matrix.md).

### Why does `npp run` have `--compile`, `--vm`, `--interp` and `--jit`?

`run` can execute through the interpreter, bytecode VM or compiled executable. `--compile` forces the compiled path; `--interp` and `--vm` select the other modes. `--jit` requires a JIT-enabled build and otherwise fails. See the [CLI reference](../tooling/commands.md).

## JIT and embedding

### Is the JIT enabled by default?

No. The CMake option `NPP_ENABLE_JIT` is off by default, and `--jit` reports that JIT is not built unless the binary was configured with it. The [JIT design](../jit-design.md) describes the optional Cranelift path, not a default build.

### Does the JIT change program semantics?

The design requires the same golden contract across compiler, VM and JIT: stdout, exit code and diagnostic code must match.

### Is there an interpreter and a bytecode VM?

The driver exposes `--interp` and `--vm`, and the repository contains [interpreter design](../interpreter-design.md) and VM sources. Both consume the analyzed program and use the same diagnostic format. Golden tests are the shared compatibility contract.

### Can N++ be embedded in a C or C++ host?

A C API lives in `src/embed/npp_embed.h` and links through the `npp_embed` target without LLVM. The host loads source, calls functions with `NppValue`, registers native functions and can set an instruction budget. See [embedding](../embedding.md) and the [embed template](../templates/embed.md).

### Is embedded execution deterministic?

The interpreter does not read time or randomness directly. A host can register `time_ms` and `random_i64` itself and control their values, which makes identical input produce identical output when scripts use only host-provided services.

## Performance, memory and errors

### Is N++ memory-safe?

No. It has limited lexical pointer and managed-allocation checks, but raw pointers, stale handles and FFI remain programmer responsibilities. `unsafe { ... }` is parsed and preserved in the AST without enforcement effect; see [defined behavior](../language/semantics.md).

### Does N++ have a garbage collector?

The C++ runtime has a conservative tracing collector for allocations routed through its managed allocator. It is per thread and cannot make arbitrary pointer values safe. The built-in emitter uses a bump arena released at exit. Prefer explicit `mem_free` for raw blocks.

### What does `defer` do?

`defer` schedules a `void` call that runs in reverse order on normal scope exit, `return`, `break` and `continue` on the LLVM backend. The built-in native backend rejects it with `NX3001`. Process aborts do not run deferred calls.

### How are integer and floating-point operations defined?

Signed integers use two's complement and wrap modulo 2^N; division by zero is an erroneous operation with a bounded diagnostic. `f32` and `f64` follow IEEE-754 with round-to-nearest-even and no fast-math. See [defined behavior](../language/semantics.md).

### What are `NX` codes?

`NX` codes are stable diagnostic identifiers grouped by stage: `NX0xxx` driver, `NX1xxx` lexer or parser, `NX2xxx` semantic analysis, `NX3xxx` backend capability and `NX9xxx` lint. Scripts should match codes, not message text; see [error codes](../error-codes.md).

### Why does `json_field` return an empty string?

A missing key returns `""`, and a real JSON string may also be empty. Call `json_value_type` first to distinguish `missing` from a string value. Array access works through root-level keys and indexes; see [std.json](../std/json.md).

### Why can't `http_get_text` distinguish failure from an empty body?

Both cases return `""` because the wrapper exposes no status code or headers. It also depends on `curl` being installed and uses a 15-second timeout and a 16 MiB capture limit; see [std.net](../std/net.md).

### How do I measure performance?

Use `npp bench file.npp --runs N` for end-to-end timing. The number includes process startup and all work in the program, so short runs are dominated by launch overhead. Compiler development uses the CMake/CTest suite; see [benchmarking](../tooling/bench.md).

## Tooling and packages

A typical pre-commit check uses only implemented flags:

```bash
npp fmt --check --all
npp lint src/main.npp
npp test
```

### Does `npp lint` fix files or emit JSON?

No. Current checks are `NX9001` trailing whitespace and `NX9002` `TODO`/`FIXME`, followed by parsing and semantic analysis. Warnings do not fail the command. `--rule`, `--fix` and `--format` are not implemented; see [linting](../tooling/lint.md).

### Is `npp fmt` a full pretty-printer?

No. It normalizes whitespace and indentation conservatively and checks that the token stream did not change. It keeps original line breaks and does not split statements or reflow long expressions. See [formatting](../tooling/fmt.md).

### What does `npp doc` generate?

It reads consecutive `///` comments in the configured entry file and writes `docs/API.md` and a standalone searchable `docs/API.html`. It is a flat listing, not a module-aware API system; see [documentation generator](../tooling/doc.md).



### Does the LSP have a complete semantic model?

No. It indexes declarations and tokens lexically, with known limits for import aliases, inferred cross-file types and duplicate global names. It does provide navigation, references, rename, formatting and quick fixes; see [LSP](../tooling/lsp.md).

### Is there an online package registry?

No. `npp pkg add` vendors a local source directory into `vendor/` and updates `npp.toml` and `npp.lock`. `npp pkg publish` writes a local `.nxpkg` archive and does not upload it; see [packages](../packages/index.md).

## Releases, site, roadmap and license

### How are releases built?

A pushed `v*` tag triggers `.github/workflows/release.yml`. The job builds and smoke-tests the compiler, packages three archives with `.sha256` sidecars, builds a Windows NSIS installer, and publishes the assets to the GitHub Release. See [versioning](../versioning.md).

### How do I verify a downloaded archive?

Download the sidecar from the same release and run `sha256sum -c` on Linux, `shasum -a 256 -c` on macOS, or compare `Get-FileHash` output on Windows. See [installation](../getting-started/installation.md) and [reproducible builds](../reproducible-builds.md).

### Where is the documentation site published?

`scripts/build_site.py` builds the static site from `README.md` and `docs/`. `.github/workflows/site.yml` publishes it to `https://fanxcz.github.io/nplusplus/` from the `main` branch. Links between pages are rewritten to generated HTML files.

### What is on the roadmap?

Near-term milestones cover reliable builds, a native-app workflow, clearer semantics, consistent library errors and tested local packages. Generic types, ownership checking, WebAssembly and a full game engine are not implemented.

### Is the self-hosted compiler or 3D engine complete?

`selfhost/` contains compiler stages written in N++, and an experimental compatibility-OpenGL 3D path exists. Neither is a finished replacement for the main C++ compiler or a full 3D engine; see the [roadmap](../development/roadmap.md).

### What license applies?

The repository is MIT licensed, with copyright held by fanxcz. The notice must be included in copies or substantial portions of distributed software. See the root `LICENSE` file and the [installation guide](../getting-started/installation.md) for distribution basics.
