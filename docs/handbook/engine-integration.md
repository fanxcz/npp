# Engine integration

N++ can be embedded in a host application through the C API in
`src/embed/npp_embed.h` and the C++ RAII wrapper in
`src/embed/npp_embed_cpp.hpp`. Two ready-made templates show the pattern for
raylib and Godot 4. Neither changes the compiler: the host links the static
`npp_embed` library and loads script source at run time.

## The common shape

Every embedding host does the same four things:

1. allocate a VM with `npp_embed_new()`;
2. register host functions with `npp_embed_register`;
3. load or reload source with `npp_embed_load` / `npp_embed_reload`;
4. call a named function with `npp_embed_call` and an instruction budget.

Scripts are trusted code. The step budget bounds runaway loops, but there is
no process isolation, file-system sandbox or capability system. Host callbacks
must not let C++ exceptions cross the C boundary.

## raylib

`npp new MyGame --template raylib` creates:

- `script.npp` — game rules as plain functions; no global state;
- `main.cpp` — window, input, drawing and the VM host;
- `CMakeLists.txt` — links raylib and `npp_embed`.

The C++ side owns `player_x` and the frame counter because N++ scripts have no
global variables. It registers `log`, `input_left` and `input_right`, which the
script declares as `extern "C"` functions. Each frame the host calls `update`,
reads the returned direction, moves the square and draws it.

Build instructions are in the generated `README.md`. The template needs raylib
installed system-wide and the `npp_embed` library from a normal N++ build.

## Godot 4

`npp new MyScriptHost --template godot` creates a GDExtension with an
`NppScript` resource:

```gdscript
var script = NppScript.new()
script.load_script(source)
script.set_budget(1000000)
var result = script.call_function("damage", [10, 5])
```

The C++ class maps Godot ints, floats, booleans and strings to `NppValue` and
back. It is a `RefCounted`, so Godot owns the lifetime and the destructor frees
the VM.

This template is opt-in: it is not built by N++ CI and needs a `godot-cpp`
checkout matching the editor version. Pass `-DGODOT_CPP_DIR=...` plus the
`npp_embed` paths to CMake, then copy the shared library and `npp.gdextension`
into `addons/npp/` in the Godot project. See the generated README for the
exact commands.

## Choosing a mode inside a host

The embedding API always uses the VM. It does not expose the JIT, the native
backend or the compiler driver. If a host needs compiled performance, compile
the script ahead of time with `npp build --backend llvm` and load the resulting
binary through the platform's dynamic loader instead; the scripting API is
meant for reloadable game rules, not for replacing the whole engine.

## Files

| Template | Purpose |
|---|---|
| [`examples/templates/embed`](../../examples/templates/embed) | Plain C host, minimal example |
| [`examples/templates/raylib`](../../examples/templates/raylib) | raylib game host |
| [`examples/templates/godot`](../../examples/templates/godot) | Godot 4 GDExtension resource |
