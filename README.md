# N++ 4.0.0-dev.2

[Русский](README.ru.md) · [Install](docs/getting-started/installation.md) · [Releases](https://github.com/fanxcz/npp/releases) · [Language reference](docs/README.md)

N++ is a statically typed language with a C++20 compiler and a desktop editor. Run a small program through the interpreter and bytecode VM, then build it with the x86-64 or LLVM backend. The [Pult controller](https://github.com/fanxcz/pultesp32s3/blob/main/firmware/native/main/controller.npp) uses the embedded toolchain to validate input and construct USB reports.

**4.0 is a development preview.** Keep [3.0.0](https://github.com/fanxcz/npp/releases/tag/v3.0.0) for stable installations. Verify downloaded archives against their SHA-256 files before extracting them.

## Try it

Save this program as `sum.npp` and add the installed `bin` directory to PATH.

```npp
fn main() {
    let count: u8 = 255
    print(count + 2)
}
```

```sh
npp check sum.npp
npp run sum.npp --vm
```

The program prints `1`. Addition wraps at eight bits. The [regression program](tests/golden/width_ops.npp) also exercises signed values, shifts and unsigned comparisons.

## Studio

![Studio running the integer regression through the bytecode VM](docs/assets/studio.png)

Open a project, select a source file and press F5. The [Studio guide](studio/README.md) covers breakpoints, Git, serial monitoring and recovery. The workspace prompt executes one shell command at a time. Interactive programs need a separate terminal.

## Compiler and targets

[Compiler architecture](docs/architecture.md) · [Backend matrix](docs/backend-support-matrix.md) · [Embedded SDK](native/README.md)

- The parser and type checker produce a shared syntax tree. The interpreter evaluates it directly. The VM lowers it to bytecode.
- The built-in emitter supports a subset of the language on x86-64 Windows and Linux. The LLVM path needs a compatible Clang toolchain. The macOS CLI targets Apple Silicon.
- The ESP32-S3 RAM loader is experimental. Persistent Pult firmware uses ESP-IDF. Host tests cannot establish USB, radio or flash behavior on a board.

## Build and test

Use CMake, Ninja, a C++20 toolchain and Python 3. Clang is needed for LLVM tests.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DNPP_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --parallel 3 --output-on-failure
```

[Walkthrough](docs/portfolio.md) · [Change log](CHANGELOG.md) · [Release process](docs/release-process.md)

Maintained by [fanxcz](https://github.com/fanxcz) under the [MIT license](LICENSE).
