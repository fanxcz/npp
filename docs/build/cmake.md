# CMake integration

CMake builds the N++ compiler and its test programs. The project's `CMakeLists.txt` sets the minimum supported CMake version to 3.20 and requests C++20. Ninja is used by the repository presets and CI, but another CMake generator can be selected explicitly.

## Requirements
The project itself requires CMake 3.20 or newer. However, the checked-in `CMakePresets.json` uses preset schema version 6, which requires CMake 3.25 or newer. Use CMake 3.25+ for the preset commands below. With CMake 3.20–3.24, use the explicit configure command shown further down instead.


- CMake 3.20 or newer.
- A C++20-capable compiler and a compatible build tool.
- Ninja when using the checked-in presets or the commands below.
- SDL2 development libraries are optional for compiling the compiler; without them, graphics/audio runtime features may be unavailable.
- A working Clang/C++ toolchain is needed for N++ programs that use the LLVM fallback. Supported built-in-native-subset programs do not need LLVM to be installed.

## Configure, build, and test

From the repository root:

```sh
cmake --preset=release
cmake --build --preset=release
ctest --test-dir build --output-on-failure
./build/npp --version
./build/npp self-test
```

For a debug build, replace `release` with `debug`. Or use explicit CMake options:

```sh
cmake -S . -B build -G Ninja -DNPP_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

On Windows, the resulting compiler is normally `build/npp.exe`; on Linux and macOS it is `build/npp`.

## Available presets

The checked-in `CMakePresets.json` defines `default`, `debug`, `release`, and `relwithdebinfo`. Windows-only presets include `msvc` and `vcpkg`. Inspect their actual settings with:

```sh
cmake --list-presets
```

The `vcpkg` preset expects `VCPKG_ROOT` to point to a configured vcpkg checkout and uses its CMake toolchain file.

## Run focused tests

To inspect failures, use:

```sh
ctest --test-dir build --output-on-failure
```

