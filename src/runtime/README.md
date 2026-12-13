# N++ native runtime sources

**Author and maintainer:** [fanxcz](https://github.com/fanxcz)

The runtime is compiled as a single translation unit. runtime.cpp includes the smaller .inc fragments in the order required by their declarations and shared state. The fragments are not standalone C++ translation units.

Many runtime components share process-wide state: graphics windows and renderers, texture/font/canvas registries, audio mixers, and managed-allocation bookkeeping. Moving fragments into separate translation units requires an explicit design for the lifetime and visibility of that state.

## Directory map

| Directory | Contents |
|---|---|
| core/ | Platform prelude, allocator/GC helpers, arguments, random, shell and system functions |
| graphics/ | SDL/GL declarations and bindings, window lifecycle, 2D/3D drawing, canvas and text |
| audio/ | WAV decoding, PCM mixing, sound and music playback |
| io/ | Console input/output, file helpers and native input |
| data/ | JSON helpers and SQLite bindings |
| strings/ | UTF-8 and string builtins |
| collections/ | List and array runtime helpers |
| ui/ | Immediate-mode widgets and layout primitives |
| game/ | Physics, scenes and ECS helpers |
| math/ | Scalar math functions |
| memory/ | Raw memory builtins |
| net/ | HTTP client helpers |
| crypto/ | SHA-256 implementation |

runtime.c is an optional C fallback used by selected build paths. It is not a replacement for every C++ runtime feature.

## Add or change a runtime function

1. Put the implementation in the matching topic directory.
2. Keep the fragment's surrounding namespace and linkage context in mind; runtime.cpp controls that context.
3. Add a new fragment include to runtime.cpp in dependency order.
4. Update the builtin signature/semantic mapping where required.
5. Add a focused runtime or N++ regression test.
6. Build and run the relevant CTest targets.

~~~sh
cmake --build build
ctest --test-dir build -R 'npp_runtime_' --output-on-failure
~~~

## Dependency notes

SDL2 and companion libraries are optional at configure time. A successful compiler build without them does not mean graphics, audio, font, or UI calls are usable. SQLite and other host libraries likewise depend on the target build configuration.

Do not claim a runtime function is available on every operating system until its native dependency, ABI, and runtime behavior have been tested on that target.
