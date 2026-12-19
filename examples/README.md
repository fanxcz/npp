# N++ examples

**Author and maintainer:** [fanxcz](https://github.com/fanxcz)

The examples in this directory are small, source-first demonstrations of N++ syntax, standard-library modules, native runtime APIs, and application patterns. They are intended to be inspected, checked, and adapted; they are not a catalogue of production-ready games or applications.

Run commands from the repository root unless an example explicitly changes its working directory.

## First programs

| File | Demonstrates |
|---|---|
| hello.npp | Minimal main and console output |
| control_flow.npp | Branching and loops |
| break_continue.npp | Loop control |
| arrays.npp | Fixed arrays and indexing |
| structs.npp | Struct declarations and values |
| enums_match.npp | Enums and pattern matching |
| imports.npp | Local and standard-library imports |
| ffi.npp | External function declarations on supported compiled paths |
| memory.npp | Runtime-managed and explicit memory helpers |

## Runtime and application examples

| File | Demonstrates |
|---|---|
| ui_playground.npp | UI widgets and layout helpers |
| native_app.npp | Native application window workflow |
| native_graphics_game.npp | Basic 2D graphics loop |
| game2d_starter.npp | Asset-light 2D game helper APIs |
| game2d_platformer.npp | Tilemap-based platformer mechanics |
| neon_survivor.npp | Small arena-survival game example |
| vector_lab.npp | Vectors, collisions, animation, and movement |
| npp_paint.npp | Native raster painting application |
| terminal_game.npp | Terminal input and grid movement |
| audio_demo.npp | Audio runtime entry points |
| fonts_demo.npp | Font loading and text rendering |
| particles_demo.npp | Particle helpers |
| native_3d.npp | Experimental 3D runtime path |

Other files demonstrate collections, environment and process helpers, timers, text tools, editor workflows, and legacy examples labelled with their original version.

## Templates

examples/templates/ is used by npp new. The current templates include CLI, app, game, 3D, paint, server, library, embedding, Godot, and raylib examples. Read each template's own README before treating it as a tested deployment setup. In particular, the Godot and raylib integrations require separately installed SDKs and a locally built embedding library.

## Check and run

~~~sh
npp check examples/hello.npp
npp run examples/hello.npp

npp check examples/vector_lab.npp
npp run examples/vector_lab.npp
~~~

Graphics and audio samples need the corresponding optional runtime libraries and a usable display/audio environment. The compiler may still build without those dependencies, but the related runtime features will not work.

## Assets

Shared example assets live in assets/. Their users are listed in assets/README.md. Do not remove or rename an asset without checking references in source and documentation.

## Low-level x86-64 assembly

N++ does not currently import EasyASM source files or provide inline assembly syntax. For standalone low-level assembly examples, see the separate [EasyASM examples catalog](https://github.com/fanxcz/easyasm/tree/main/examples). For the exact interoperability boundary and staged plan, read [assembler integration](../docs/assembler-integration.md).
