# N++ and raylib embedding template

**Author and maintainer:** [fanxcz](https://github.com/fanxcz)

This template demonstrates a small C++ raylib host that runs N++ game logic from script.npp. Rendering and the window remain in raylib; script functions provide a simple update/state interface.

## Requirements

- raylib 4.x or 5.x with a CMake package or manually supplied include/library paths.
- A built N++ embedding library (npp_embed) and src/embed/npp_embed.h.
- A C++17-compatible compiler for the host application.

## Configure and build

~~~sh
cmake -S . -B build-host \
  -DNPP_EMBED_INCLUDE=/path/to/nplusplus/src/embed \
  -DNPP_EMBED_LIBRARY=/path/to/nplusplus/build/libnpp_embed.a
cmake --build build-host
./build-host/raylib_script_host script.npp
~~~

On Windows use the library file produced by the Windows build. When raylib is not discoverable through CMake, set RAYLIB_INCLUDE_DIR and RAYLIB_LIBRARY.

## How the host works

The C++ host creates an embedding VM, registers callbacks such as logging and input queries, loads the .npp source, and calls the script's init, update, and score/state functions. Callback names and signatures must match the declarations in the script.

The example uses a finite instruction budget to stop runaway script loops. This is not process isolation: the host must treat loaded scripts as trusted code. Host callbacks must not throw exceptions through the C interface.

## Editing the script

Change script.npp and restart the host. A host that needs reload support can call the embedding API reload function with new source text, then restore any required application state.

## Status

This is an integration sample, not a prebuilt cross-platform raylib SDK. Build and run it against the exact raylib and N++ library versions selected for the host application.
