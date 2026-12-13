# Tooling Workflow

The N++ command-line tool covers the full edit-compile-check cycle from one executable. This page describes the flags that exist in the current source tree, how they fit together, and where the CLI stops short of what older examples sometimes promise. Treat `npp --help` and `npp doctor` as the final check for an installed build, and use the [CLI reference](../tooling/commands.md) when a flag is missing here.

## Command map

| Command | Real options and forms | Purpose |
|---|---|---|
| `npp new <project>` | `[--template NAME]` | Create a project directory |
| `npp init` | `[--template NAME]` | Seed the current directory |
| `npp info`, `npp assets`, `npp clean` | no arguments | Show metadata, list assets, remove `build/` |
| `npp doctor` | `[--json]` | Report compiler, runtime, stdlib and template availability |
| `npp self-test` | no arguments | Compile and run a tiny built-in-backend check |
| `npp targets` | no arguments | List recognized target names and built-in coverage |
| `npp explain-backend <file.npp>` | `[--target TRIPLE]` | Explain automatic backend selection |
| `npp build` | `[file.npp] [-o OUT] [--target TRIPLE] [--backend auto\|native\|llvm] [--emit-ir] [--release]` | Compile |
| `npp run` | same build options, plus `--interp`, `--vm`, `--jit`, `--compile` | Compile or execute |
| `npp export` | `[--target TRIPLE] [--backend ...] [-o OUT]` | Export a build artifact |
| `npp check` | `[file.npp] [--backend auto\|native\|llvm]` | Parse and analyze without emitting code |
| `npp fmt` | `[file.npp] [--check] [--all]` | Format source |
| `npp lint` | `[file.npp]` | Line checks plus semantic analysis |
| `npp doc` | no arguments | Generate `docs/API.md` and `docs/API.html` |
| `npp bench` | `[file.npp] [--runs N]` | Time repeated executions |
| `npp test` | no arguments | Run programs under `tests/programs/` |
| `npp pkg` | `init\|add\|remove\|list\|update\|build\|publish\|verify` | Local package workflow |
| `npp lsp` | no arguments | Start the stdio language server |
| `npp repl` | `[--interp]` | Interactive shell; bare `npp` also starts it |

Accepted templates are `cli`, `app`, `game`, `3d`, `paint`, `server`, `library` and `embed`. They are single-file starting points, not generated frameworks; see [project structure](../getting-started/project-structure.md) and the [template list](../templates/index.md).

## A first project cycle

```bash
npp new ToolDemo --template cli
cd ToolDemo
npp check src/main.npp
npp fmt --all
npp lint
npp build --release
npp run --release
npp test
npp doc
```

Run project-level commands from the directory containing `npp.toml`. Passing a source file overrides the configured entry for `check`, `build`, `run`, `fmt`, `lint` and `bench`; `doc`, `test`, `clean` and `info` do not take a source argument.

## Project configuration

A project is described by a small manifest. The reader accepts a narrow TOML subset: table headers, scalar `key = value` entries, and arrays; it is not a general-purpose configuration language.

```toml
[package]
name = "tool-demo"
version = "1.0.0"
description = "Small command-line utility"

[build]
entry = "src/main.npp"
artifact = "tool-demo"
target = "native"

[dependencies]
my-library = "0.3.0"
```

`[build].entry` defaults to `src/main.npp`. The `target` field feeds the default target for project builds, while `artifact` names the output. Local packages update `[dependencies]` and `npp.lock`; `npp pkg verify` compares vendored files with recorded SHA-256 values. Unknown keys should not be assumed to affect linking, optimization or cross-compilation.

## Backends and preflight checks

`--backend auto` chooses the built-in machine-code emitter when the program fits its subset and otherwise uses the LLVM path. `--backend native` forces the emitter and rejects unsupported constructs with `NX3001`; `npp check --backend native` reports the same limitation without launching Clang or LLVM.

```bash
npp check src/main.npp --backend native
npp explain-backend src/main.npp --target x86_64-linux
npp build src/main.npp -o app --target x86_64-linux --backend native
npp build src/main.npp -o app --backend llvm --emit-ir
```

`npp targets` prints recognized names, including ones the built-in emitter cannot produce. A name in that list is not a promise of code generation; consult the [backend support matrix](../backend-support-matrix.md) and [error code reference](../error-codes.md) before treating a target as supported.

## Formatting, linting, docs and benchmarks


`npp lint` reports `NX9001` for trailing whitespace and `NX9002` for `TODO` or `FIXME`, then parses and analyzes one file. Warnings do not fail the command. Configurable rules, automatic fixes and JSON output are not implemented; details live in the [linter reference](../tooling/lint.md).

`npp doc` scans consecutive `///` comments in the configured entry file and writes a flat Markdown listing plus a standalone searchable HTML page. It does not parse module trees or validate links. `npp bench` compiles once and runs the program five times by default; `--runs` requires a positive integer. Timing includes process startup, so short programs are mostly launch overhead. See [benchmarking](../tooling/bench.md).

## Language server and editors

`npp lsp` speaks JSON-RPC over standard input and output. It offers diagnostics, completion, signature help, hover, go-to-definition, references, rename, document and range formatting, quick fixes, document symbols and workspace symbol search. Resolution is lexical: import aliases and some inferred cross-file types are still limited.

```toml
[[language]]
name = "npp"
language-servers = ["npp-lsp"]

[language-server.npp-lsp]
command = "npp"
args = ["lsp"]
file-types = ["npp"]
```


## Doctor, REPL and self-test

```bash
npp doctor
npp doctor --json
npp self-test
npp repl
```

`--json` emits booleans for scripts. A missing LLVM toolchain is not fatal by itself because supported programs can use the built-in backend. The REPL accepts N++ expressions, keeps bindings between entries and stores up to 500 history lines; `NPP_HISTORY_FILE` selects the file. Inside it, use `:help`, `:vars`, `:history`, `:clear` and `:quit`. Redirected input switches to plain line mode so automation stays predictable.

## Packages and CI usage

```bash
npp pkg init
npp pkg add ../my-library
npp pkg list
npp pkg verify
npp pkg publish
npp pkg remove my-library
```

Only local vendoring is implemented. `publish` writes a ZIP-formatted `.nxpkg` file under `dist/`; it does not upload to a registry.

A minimal CI job can rely on the same commands:

```bash
set -euo pipefail
npp doctor --json
npp fmt --check --all
npp lint src/main.npp
npp test
npp build --release
npp self-test
```

## Common pitfalls

- Options shown in older notes, such as `lint --fix`, `bench --warmup` or `doc --out`, are rejected by the driver.
- `--backend native` is a capability boundary, not a slower LLVM mode. Use `npp check --backend native` first.
- `npp bench --runs 0` and `npp bench --runs abc` fail; the count must be a positive integer.
- The LSP writes protocol data to stdout. Editor wrappers must send logs elsewhere or the stream breaks.
- On Windows, `npp run file.npp` keeps an open console alive; a double-clicked `.exe` may close immediately. The generated `Run-NAME.bat` holds output on screen.
- Execution-mode flags are accepted by `run`. `--jit` fails when the binary was built without `-DNPP_ENABLE_JIT=ON`.

Planned improvements are tracked in the [roadmap](../development/roadmap.md).
