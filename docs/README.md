# N++ documentation

**Author and maintainer:** [fanxcz](https://github.com/fanxcz)

This is the documentation index for the N++ 4.0 development source line (4.0.0-dev.1). It describes the implementation in this repository, not an aspirational language design. A parser accepting syntax does not prove that every interpreter, compiler backend, runtime, or target supports it.

When documentation and executable behavior disagree, treat the source code and regression tests as authoritative and report the discrepancy.

## Current development components

- [Embedded CLI and RAM tools](../native/README.md)
- [ESP-IDF Embedded SDK](../examples/esp32/SDK.md)
- [Studio 1.0 preview](../studio/README.md)
- [Pult Native 6](https://github.com/fanxcz/pultesp32s3)
- [Release and CI maintenance](release-process.md)
- [Russian installation](getting-started/installation.ru.md)
- [Separate Platform preview PR #5](https://github.com/fanxcz/npp/pull/5)

## Start here

| Guide | What it covers |
|---|---|
| [Main README](../README.md) | Installation, first program, execution modes, platforms and build |
| [Language specification](language-spec.md) | Normative syntax and language behavior |
| [Language overview](language/overview.md) | Core language model |
| [Syntax reference](language/syntax.md) | Tokens, expressions and declarations |
| [Types](language/types.md) | Scalars, strings, arrays, slices, structs and enums |
| [Functions](language/functions.md) | Functions, parameters and return values |
| [Control flow](language/control-flow.md) | Branches, loops, loop control and match |
| [Modules and imports](language/modules.md) | Standard and local imports |
| [Error handling](language/error-handling.md) | Current Option/Result helpers and propagation limits |
| [Defined semantics](language/semantics.md) | Defined behavior and restrictions |

## Compiler and execution

| Guide | What it covers |
|---|---|
| [Backend support matrix](backend-support-matrix.md) | Feature coverage by backend |
| [Backend handbook](handbook/backends.md) | Backend architecture and selection |
| [Native backend](tooling/native-backend.md) | Built-in x86-64 emitter and current subset |
| [Backend explainer](tooling/backend-explainer.md) | How `npp explain-backend` reports a decision |
| [Platform support](development/platform-support.md) | Host builds versus executable target support |
| [Interpreter design](handbook/interpreter-guide.md) | Tree interpreter behavior |
| [VM guide](handbook/vm-guide.md) | Bytecode execution model |
| [JIT guide](handbook/jit-guide.md) | Optional JIT scope and constraints |
| [EasyASM integration](assembler-integration.md) | Current boundary and staged assembly integration plan |
| [Memory model](architecture/memory-model.md) | Allocation, pointers and lifetime limitations |

## Standard library and runtime

The module inventory and limitations are maintained in [stdlib/README.md](../stdlib/README.md). A module being present does not imply that it is available in every backend or on every operating system.

| Area | Reference |
|---|---|
| Files, processes and environment | [Standard library overview](../stdlib/README.md) |
| Strings and text | [Standard library overview](../stdlib/README.md) |
| JSON, TOML and YAML | [Standard library overview](../stdlib/README.md) |
| Math, random and identifiers | [Standard library overview](../stdlib/README.md) |
| Collections and data structures | [Standard library overview](../stdlib/README.md) |
| Graphics, input, audio and UI | [Standard library overview](../stdlib/README.md) |
| Native runtime implementation | [Runtime source guide](../src/runtime/README.md) |
| Standard-library usage patterns | [Stdlib cookbook](handbook/stdlib-cookbook.md) |

Host-library-backed features may require SDL, SQLite, zlib, or other platform dependencies. Consult the module documentation and run the relevant checks on the actual target before relying on them.

## CLI and developer tools

| Tool | Reference |
|---|---|
| Command-line interface | [CLI reference](tooling/commands.md) |
| Formatter and linter | [Formatting and linting](tooling/fmt.md) |
| Documentation generator | [Documentation generation](tooling/doc.md) |
| Language server | [LSP guide](tooling/lsp.md) |
| Package manifests and local vendoring | [Packages guide](packages/index.md) |
| Benchmarking | [Performance guide](handbook/performance.md) |
| Diagnostics | [Error codes](error-codes.md) |
| Embedding | [Embedding guide](handbook/embedding-guide.md) |

## Examples and integrations

- [Examples index](../examples/README.md)
- [Shared example assets](../examples/assets/README.md)
- [Godot 4 embedding template](../examples/templates/godot/README.md)
- [raylib embedding template](../examples/templates/raylib/README.md)

Examples are demonstrations, not guarantees of production readiness. Graphics and audio examples may require optional native libraries and a suitable desktop environment.

## Building, testing and contributing

- [Build from source](development/building.md)
- [Testing strategy](development/testing.md)
- [Platform support](development/platform-support.md)
- [Architecture](architecture/index.md)
- [Extending N++](development/extending.md)
- [Promoting N++](handbook/promotion.md)
- [Contributing](../CONTRIBUTING.md)
- [Security policy](../SECURITY.md)
- [Changelog](../CHANGELOG.md)

For compiler changes, run the focused regression test first, then the full CTest suite. Do not mark a platform or backend as supported solely because the host compiler itself builds there.

## Project authorship

N++ is authored and maintained by **[fanxcz](https://github.com/fanxcz)**. Contributions and issue reports should follow the repository's [contribution guidelines](../CONTRIBUTING.md).
