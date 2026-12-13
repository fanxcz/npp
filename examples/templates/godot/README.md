# N++ embedding template for Godot 4

**Author and maintainer:** [fanxcz](https://github.com/fanxcz)

This directory is an integration template for hosting N++ scripts inside a Godot 4 project. It exposes an NppScript resource to GDScript through a native GDExtension and the N++ C embedding API.

This is source code, not a prebuilt extension. It is not built by the normal N++ CMake build or the repository's standard CI matrix.

## Requirements

- A Godot 4.x editor/runtime.
- A godot-cpp checkout generated for the exact Godot version used by the project.
- A built npp_embed library and the public header in src/embed/.
- A C++ compiler and CMake compatible with both projects.

## Build outline

~~~sh
git clone -b 4.2 --recursive https://github.com/godotengine/godot-cpp
cmake -S . -B build \
  -DGODOT_CPP_DIR=/path/to/godot-cpp \
  -DNPP_EMBED_INCLUDE=/path/to/nplusplus/src/embed \
  -DNPP_EMBED_LIBRARY=/path/to/nplusplus/build/libnpp_embed.a
cmake --build build
~~~

The godot-cpp branch and library filename must match the installed Godot version and host platform. Copy the produced shared library and npp.gdextension into the corresponding addons/npp/ directory of the Godot project.

## Script usage

~~~gdscript
@onready var script = NppScript.new()

func _ready():
    var file = FileAccess.open("res://script.npp", FileAccess.READ)
    script.load_script(file.get_as_text())
    script.set_budget(1000000)

func compute(a: int, b: int) -> int:
    return script.call_function("add", [a, b])
~~~

The wrapper converts supported Godot scalar values to N++ values. Errors are exposed through last_error(). The instruction budget limits interpreter work; it is not process isolation or a security sandbox.

## Host callbacks and threading

Register native callbacks with the embedding API and declare matching extern "C" functions in N++. Keep Godot API calls on the Godot main thread. Do not let C++ exceptions cross the C ABI boundary.

## Status

The template requires a project-specific build and runtime test. Check compatibility against the exact Godot, compiler, and operating-system versions used by your project before shipping it.
