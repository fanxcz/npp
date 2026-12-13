# N++ standard library

**Author and maintainer:** [fanxcz](https://github.com/fanxcz)

The stdlib/ directory contains N++ modules imported by source files. A module file existing in this directory does not guarantee that all of its runtime dependencies are available on every platform or that every backend can compile it.

## Modules

| Module | Current subject |
|---|---|
| accounts | Account and chart-of-accounts helpers |
| audio | Optional sound and music runtime wrappers |
| ecs | Built-in 2D entity store and update/draw helpers |
| image | Optional texture loading, drawing and filtering |
| input | Keyboard, mouse and window-event helpers |
| cli | Command-line arguments, flags and typed scalar options |
| log | Console log levels and message formatting |
| animation2d | Time-based frame and easing helpers |
| assets | Resource and asset helpers |
| audio2d | Sound and tone helpers over the native audio runtime |
| base64 | Strict UTF-8 text Base64 encoding and decoding helpers |
| camera2d | 2D camera transforms and bounds helpers |
| collections | Collection/list utility functions |
| compress | Optional zlib/GZIP compression for UTF-8 text (LLVM runtime) |
| collision2d | 2D overlap and movement collision helpers |
| crypto | SHA-256 and HMAC-SHA-256 helpers |
| datetime | Calendar/date utilities |
| db | SQLite runtime bindings |
| deque | Double-ended queue helpers |
| engine2d | 2D window, frame, input and drawing helpers |
| env | Environment-variable access |
| fs | File read/write/existence helpers |
| fx | Foreign-exchange helpers for accounting workflows |
| io | Console read helpers |
| json | JSON value and field helpers |
| ledger | Accounting ledger helpers |
| map | Map/key-value helpers |
| math | Powers, roots, logarithms, trigonometry and advanced scalar math |
| memory | Memory allocation and release helpers |
| money | Integer-minor-unit money operations |
| navigation | Grid route facade over pathfinding2d |
| noise | Seeded 1D value, 2D value, Perlin and fBm noise |
| net | HTTP text-fetch helper over the runtime |
| option | Concrete Option enum helpers |
| os | Command-line arguments and operating-system helpers |
| platform | Pure-N++ host detection and portable path helpers |
| pathfinding2d | Grid-based 2D pathfinding |
| particles | Particle creation, update, draw and lifetime helpers |
| process | Shell-free process launch and stdout capture |
| test | Lightweight assertion helpers for executable tests |
| toml | Flat scalar TOML configuration reader |
| yaml | Flat scalar YAML mapping reader |
| periods | Accounting period helpers |
| physics2d | 2D motion and physics helpers |
| projectile2d | 2D projectile motion and collision helpers |
| random | Runtime and deterministic seeded random helpers |
| regex | Bounded byte-oriented regular-expression subset |
| result | Concrete Result enum helpers |
| set | Set helpers |
| shell | Process and shell helpers |
| sprite2d | Texture/sprite-sheet helpers |
| statements | Accounting report helpers |
| string | String and UTF-8 helpers |
| sys | System timing, input and exit helpers |
| text | Text-processing helpers |
| tilemap | Tilemap data and access |
| tilemap_render | Tilemap rendering helpers |
| time | Clock and sleep helpers |
| ui | UI widgets and layout helpers |
| uuid | UUID helpers |
| vat | VAT calculations |
| vec2 | 2D vector helpers |
| vec3 | 3D vector helpers |

## Important limitations

- std.net currently exposes an HTTP text-fetch helper; it is not a full TCP/UDP socket API, HTTP server, or WebSocket implementation.
- std.toml and std.yaml intentionally parse only documented flat/scalar subsets; they are not complete format implementations.
- std.regex is a bounded byte-oriented regex subset, not PCRE/ECMAScript.
- std.base64 handles UTF-8 text only; N++ strings cannot represent arbitrary binary buffers or embedded NUL.
- std.log writes to the console only. File sinks need append-safe runtime I/O.
- std.process uses shell-free argv execution; captured output is available only through the LLVM runtime.
- std.crypto provides SHA-256 and HMAC-SHA-256. It does not expose AES, a secure random generator, authenticated encryption or password hashing.
- std.compress currently provides zlib-wrapped DEFLATE and GZIP for UTF-8 text only; ZIP containers and arbitrary binary buffers are not supported.
- std.json provides concrete JSON helpers; it is not a general schema-driven serialization framework.
- std.db depends on the SQLite native runtime binding being present in the build.
- engine2d, audio, audio2d, ecs, image, input, sprite2d, camera2d, tilemap_render, and UI functions depend on optional native graphics/audio libraries.
- std.ecs wraps the current fixed-field 2D entity store; it is not a generic user-component ECS.
- std.noise provides deterministic value/gradient noise, not Simplex noise.
- Option and Result are concrete enum helpers. They do not provide general generic runtime containers or automatic trait-based conversions.
- A module's availability in LLVM does not imply support in the built-in native backend. Check the backend support matrix and run npp check with the intended backend.

## Import and use

Local source files can import a standard module using the language import syntax supported by the compiler:

~~~npp
import std.math

fn main() {
    print(abs(-12))
}
~~~

Consult the matching page under docs/std/ before depending on an API. Tests under tests/regression_programs/ and tests/native_programs/ show the call patterns currently used by the compiler and runtime.
