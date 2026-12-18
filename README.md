# N++ 4.0.0-dev.1

**Author and maintainer:** [fanxcz](https://github.com/fanxcz)

[Download Signal Lab Preview for Windows / Linux](https://github.com/fanxcz/npp/releases/tag/studio-signal-lab-1) · [Run the virtual GPIO and Pult demos](studio/README.md#signal-lab-two-desktop-probes-without-a-board)

N++ is a statically typed programming language with a C++20 compiler, an AST interpreter, a bytecode VM, a built-in x86-64 code emitter, and an LLVM-based compilation path. Source files use the .npp extension; the command-line executable is npp.

[Five-minute demo](docs/portfolio.md) · [Native SDK and measurements](native/README.md) · [Studio](studio/README.md) · [Pult controller](https://github.com/fanxcz/pultesp32s3)

![Studio building an ESP32-S3 RAM image and inspecting its entry point](docs/studio-lab.png)

This repository is the source of truth for the language. The documentation distinguishes implemented behavior from experimental facilities and roadmap work. A syntax feature being accepted by the parser does not automatically mean every execution mode or target supports it.

[![Build](https://github.com/fanxcz/npp/actions/workflows/build.yml/badge.svg)](https://github.com/fanxcz/npp/actions/workflows/build.yml)
[![Quality](https://github.com/fanxcz/npp/actions/workflows/quality.yml/badge.svg)](https://github.com/fanxcz/npp/actions/workflows/quality.yml)
[![Version](https://img.shields.io/badge/version-4.0.0--dev.1-blue.svg)](CHANGELOG.md)
[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

[ESP32-S3 web panel](native/esp_lab.html) · [Desktop app](native/esp_lab.py) · [GPIO and boot controls](native/ESP-Lab.md)

[Scope 02](https://fanxcz.github.io/npp/scope/) — Open GPIO NDJSON or a Pult JSON recording. HID traces use packet order because the export contains no timestamps.

[CoreForge](https://fanxcz.github.io/npp/coreforge/) · [Windows / Linux](https://fanxcz.github.io/npp/coreforge/CoreForge.zip) — run RV32IM code, inspect registers and send GPIO traces back to the workbench. The included teaching compiler supports a small N++ subset. ESP32-S3 binaries require Xtensa.

## Pult traces

Open the [virtual controller](https://fanxcz.github.io/pultesp32s3/simulator.html), press ← and look for `06 03 00 50 00 00 00 00`. Clear the log before recording a scenario. The JSON button exports the last 64 accepted packets in chronological order.

From the N++ root, put the exported file next to the README. With npp and a C compiler on PATH and pultesp32s3 checked out alongside npp, run

```sh
python native/signal_lab.py npp ../pultesp32s3/firmware/native/main/controller.npp --trace pult-trace.json --json
```

Omit `--json` for the report viewer. This runs trusted controller code on the host. Packet order is preserved, timing is not recorded.

## Start here

[Release and CI maintenance](docs/release-process.md)

**Stable:** [3.0.0](https://github.com/fanxcz/npp/releases/tag/v3.0.0). **4.0.0-dev.1** is the development source version, not a released package until the workflow succeeds. [Installation](docs/getting-started/installation.md) · [Установка и первый проект](docs/getting-started/installation.ru.md) · [Actions](https://github.com/fanxcz/npp/actions) · [Virtual Lab](native/lab/README.ru.md).

[Virtual Lab · English](https://fanxcz.github.io/npp/lab/?lang=en) · [Русский](https://fanxcz.github.io/npp/lab/?lang=ru) · [3D models & offline lab](https://github.com/fanxcz/npp/releases/tag/lab-3d-1) · [Studio and SDK](https://github.com/fanxcz/npp/releases) · [Debugger and panels](LOCAL-PREVIEW.md)

**4.0 development preview:** experimental embedded SDK, compiler and Studio changes. The published stable release remains separate until the release checks pass.
Published archives support Windows x64, Linux x86-64 and macOS arm64. See the [Studio quick
start](studio/README.md) for the Arduino-free ESP32-S3 SuperMini example,
verification commands and a short interview demo. The RAM image workflow and ESP-IDF persistent firmware workflow are separate; physical-board validation is separate from build, image and loopback tests.

~~~npp
fn add(a: i64, b: i64) -> i64 {
    return a + b
}

fn main() {
    let answer = add(20, 22)
    print(answer)
}
~~~

Save this as hello.npp, then run:

~~~sh
npp check hello.npp
npp run hello.npp
~~~

For the first project:

~~~sh
npp new HelloNpp --template cli
cd HelloNpp
npp run
~~~

## Execution modes and compilation backends

npp run file.npp uses the bytecode VM by default. Choose an interpreter explicitly when comparing behavior:

~~~sh
npp run file.npp --vm
npp run file.npp --interp=tree
npp run file.npp --jit
~~~

The JIT is optional at build time (-DNPP_ENABLE_JIT=ON) and currently accelerates only a very small recognized integer-binary function shape. It is not a general-purpose optimizing JIT.

Compiled output uses one of two backends:

| Backend | Output and requirements |
|---|---|
| --backend native | Built-in x86-64 emitter for Windows PE and Linux ELF, restricted to the documented native subset; no external C++ compiler is needed for programs in that subset |
| --backend llvm | LLVM IR plus a compatible clang++-style driver (NPP_CXX may select it); covers a broader language subset, subject to the installed target toolchain |
| --backend auto | Uses the built-in emitter when the program fits its subset; otherwise selects the LLVM path |

Use npp explain-backend file.npp to see why auto selects a backend. Use npp check file.npp --backend native to test subset compatibility without invoking the external compiler. npp doctor reports detected toolchains and installed runtime files.

The built-in emitter is not a cross-platform backend: it currently emits x86-64 Windows and Linux executables. macOS compiler builds are covered by CI, but the built-in emitter has no macOS output emitter. ARM64, Android, iOS and WebAssembly must not be treated as supported release targets merely because LLVM IR can be produced.

See the [ESP32 roadmap](docs/development/esp32-roadmap.md) for the current embedded implementation and remaining validation.

## Embedded development in 4.0

| Component | Current scope |
|---|---|
| Embedded C backend | Typed integers, booleans, scalar records, checked fixed arrays, typed pointers and immutable UTF-8 strings |
| Freestanding RAM tools | Experimental ELF/BIN generation for ESP32, S2, S3, C3 and C6; no ESP-IDF runtime; never flash RAM images |
| Embedded SDK | 22 N++ module files, including optional USB HID/MSC, Wi-Fi, BLE, HTTP, WebSocket, FAT and OTA adapters built with ESP-IDF |
| Studio 1.0 preview | Editor, LSP, board discovery, verified-backup flasher, ELF analysis, external GDB and host simulation |
| Pult Native 6 | N++ controller with separately built ESP-IDF hardware profiles |
| Platform preview (separate PR) | Package catalog, visual firmware editor and Virtual Lab; not part of main until merged |

See [Embedded SDK](examples/esp32/SDK.md), [native tools](native/README.md), [Studio](studio/README.md), and [Virtual Lab](native/lab/README.ru.md). Neither the IDF firmware path nor the RAM experiment constitutes a direct Xtensa/RISC-V machine-code compiler. Hardware validation is separate from build checks.

## Language at a glance

The current compiler front end and semantic analyzer include fixed-width integer and floating-point types, bool, string, pointers, fixed arrays, slices, structs, enums, generic function templates, imports, and explicit function signatures. Control flow includes if, while, range and collection for loops, break, continue, return, defer, and match.

The standard type checker enforces declared types, mutability, function signatures, and supported match exhaustiveness rules. This is not a Rust-style ownership system: N++ does not promise general memory safety. Read the memory model and defined behavior before relying on pointer or lifetime behavior.

The Option and Result modules currently provide concrete enum-based helpers; they are not yet general built-in generic algebraic data types. Generic functions are monomorphized by the analyzer, but this does not create generic runtime containers or trait/interface dispatch.

## Standard library and runtime

stdlib/ contains N++ modules for console and file I/O, environment and process helpers, time, strings, JSON, SQLite bindings, HTTP GET, SHA-256, math, random values, collections, UUIDs, and 2D game helpers. The exact module list and current API surface are in stdlib/README.md.

Important scope notes:

- std.net currently exposes an HTTP text-fetch helper; it is not a complete TCP/UDP networking stack or HTTP server framework.
- std.crypto currently provides SHA-256 helpers; it is not a complete cryptographic suite.
- std.json and the collection modules have concrete APIs; do not assume full JSON schema derivation or a standard-library-wide generic container ABI.
- SDL-backed graphics, audio, font, and UI functions depend on optional native libraries. Availability varies with build and host dependencies.
- std.db binds SQLite where the runtime was built with the corresponding dependency.
- The 3D graphics path is experimental and should not be confused with a production game engine.

src/runtime/ contains the host runtime implementation. It is compiled as a single translation unit through runtime.cpp; see its README before splitting or moving .inc fragments.

## Developer tools

The CLI includes project creation, build/run/check, formatting, linting, documentation generation, benchmarking, tests, package-manifest commands, an LSP server, backend explanation, target listing, diagnostics, and a REPL:

~~~sh
npp --help
npp doctor
npp check src/main.npp
npp fmt --check src/main.npp
npp lint src/main.npp
npp doc
npp bench src/main.npp --runs 10
npp test
npp self-test
npp lsp
~~~

npp pkg supports local vendoring and local package archives. publish does not currently upload packages to a hosted public registry. npp export stages a project binary and project resources for the configured compilation target; it does not supply finished Android, iOS, or WebAssembly export templates.

## Platform status

| Host or target | Compiler / interpreter | Built-in native emitter | LLVM path / packaging |
|---|---|---|---|
| Windows x86-64 | CI build and tests | Windows x86-64 PE subset | LLVM path requires a compatible configured compiler; Windows x64 release packages are provided when attached to a release |
| Linux x86-64 | CI build and tests | Linux x86-64 ELF subset | LLVM path requires a compatible configured compiler; Linux x64 release archives are provided when attached to a release |
| macOS CI hosts | Compiler build and tests | No built-in macOS emitter | LLVM/Clang can be used where the installed SDK and linker support the target; check the current release assets for packaged binaries |
| Linux / Windows ARM64 | Not a first-class tested host in the current CI matrix | No ARM64 built-in emitter | Requires target-specific LLVM toolchain and runtime verification |
| Android | Not a first-class tested target | No | No complete supported export/runtime package |
| iOS | Not a first-class tested target | No | No complete supported export/runtime package |
| WebAssembly / WASI | Not a first-class tested target | No | No complete supported export/runtime package |

Host compiler builds, generated executable targets, runtime APIs, and downloadable release packages are separate things. See the platform support page before selecting a deployment target.

## Install

Check the GitHub Releases page for the current downloadable artifacts and checksums. The repository provides installation scripts:

~~~sh
curl -fsSL https://raw.githubusercontent.com/fanxcz/npp/main/scripts/install.sh | bash
~~~

~~~powershell
irm https://raw.githubusercontent.com/fanxcz/npp/main/scripts/install.ps1 | iex
~~~

The exact available archive/installer names are release-specific. Do not assume an artifact exists for a platform unless it is attached to that release.

## Build from source

Requirements: CMake, a C++20 compiler, and the platform build tools. LLVM compilation of generated programs additionally needs a compatible clang++ driver. SDL2 and its companion libraries are optional and are required only for the corresponding graphics/audio runtime features.

~~~sh
git clone https://github.com/fanxcz/npp.git
cd npp
cmake --preset=release
cmake --build --preset=release

./build/npp --version
./build/npp self-test
ctest --test-dir build --output-on-failure
~~~

See installation and prerequisites and building from source.

## Repository layout

| Path | Purpose |
|---|---|
| src/compiler/ | Lexer, parser, semantic analysis, interpreters, VM, JIT adapter, LLVM and native backends, CLI |
| src/runtime/ | Native host runtime for I/O, data, graphics, audio, networking helpers and math |
| src/embed/ | C embedding interface |
| stdlib/ | Standard-library modules written in N++ |
| selfhost/ | Partial compiler components written in N++; not a complete self-hosting compiler |
| examples/ | Language, runtime, application and game examples |
| tests/ | C++ unit tests, N++ fixtures, golden tests, parity tests and fuzz harnesses |
| docs/ | Language, backend, runtime, platform and contributor documentation |
| scripts/ | Installers, repository audits and documentation/site scripts |
| native/ | Embedded CLI, RAM tools, [Virtual Lab](native/lab/README.ru.md) and ESP-IDF SDK |
| studio/ | Desktop editor and device-development tools |

## Tests

For a project, npp test runs source files under its tests/programs/ directory; it is not the same as the compiler repository's full suite. npp self-test runs a small compiler smoke test.

For compiler development, run the CMake/CTest suite:

~~~sh
cmake --preset=release
cmake --build --preset=release
ctest --test-dir build --output-on-failure
~~~

Tests are only considered passed when those commands have actually completed successfully on the relevant host. The backend and platform matrices explain which test groups are conditional on operating system, toolchain, SDL, and optional JIT availability.

## Documentation

Start with [documentation index](docs/README.md), [language specification](docs/language-spec.md), [manual](docs/manual.md), [backend support](docs/backend-support-matrix.md), [platform support](docs/development/platform-support.md), [standard library](stdlib/README.md) and [CLI reference](docs/tooling/commands.md).

## License

N++ is distributed under the MIT License.

## N++ Studio desktop

[Studio 1.0 Preview](studio/README.md) provides a Tkinter source editor and ESP32 development frontend. N++ remains the compiler and firmware language. The experimental SDL-based N++ editor is also retained in `studio/`.
