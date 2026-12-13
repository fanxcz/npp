# Standard Library Overview

The current checked-in standard library consists of small wrapper modules. Importing a module loads its functions into the program; use the names declared in the source files (for example, `fs_read`), rather than assuming methods such as `fs.read_to_string` exist.

## Current modules

| Module | API | Notes |
|---|---|---|
| [`std.io`](io.md) | `read_line`, `read_i64`, `read_f64` | Prompted console input |
| [`std.fs`](fs.md) | `fs_read`, `fs_read_checked`, `fs_write`, `fs_exists` | Whole-file string I/O, including unambiguous checked reads |
| [`std.collections`](collections.md) | `int_list_*`, `string_list_*` | Checked typed growable lists; not generic containers |
| [`std.option`](option.md) | `option_some`, `option_none`, `option_try_unwrap`, `option_unwrap_or` | Concrete i64 payload; not generic |
| [`std.result`](result.md) | `result_ok`, `result_err`, `result_try_unwrap`, `result_unwrap_or`, `result_try_error` | i64 success payload and string error; not generic |
| [`std.net`](net.md) | `http_get_text` | One simple HTTP GET text helper |
| [`std.base64`](base64.md) | Canonical Base64 encode/decode for UTF-8 text | Strict padding and UTF-8 validation; no binary buffer support |
| [`std.audio`](audio.md) | Sound/music playback, volume and tone | Optional SDL audio runtime |
| [`std.ecs`](ecs.md) | Entity creation, transforms, movement, collision, draw | Fixed component fields only; optional graphics runtime |
| [`std.image`](image.md) | Load/unload/query/draw/filter textures | Optional SDL/OpenGL runtime and image loader support |
| [`std.input`](input.md) | Keyboard, mouse and window events | Requires the graphics window event loop |
| [`std.navigation`](navigation.md) | Find and inspect paths | Facade over `std.pathfinding2d` |
| [`std.particles`](particles.md) | Particle create/update/draw/lifetime management | Optional SDL/OpenGL graphics runtime |
| [`std.noise`](noise.md) | 1D value, 2D value, gradient Perlin and fBm noise | Seeded pure N++; no Simplex implementation |
| [`std.regex`](regex.md) | Literal, dot, quantifier, anchor and escape matching | Bounded byte-oriented subset; no groups/classes/alternation |
| [`std.cli`](cli.md) | Argument access, flags and `--key=value` options | OS argument access |
| [`std.log`](log.md) | DEBUG/INFO/WARN/ERROR console messages | No file sink or global filter |
| [`std.process`](process.md) | `process_run`, `process_capture` | Shell-free; capture is LLVM-runtime-only |
| [`std.test`](test.md) | Boolean, integer and string assertions | Assertions print failures and return a boolean |
| [`std.toml`](toml.md) | Root keys and one-level section scalar access | Flat subset, not full TOML |
| [`std.yaml`](yaml.md) | Root-level scalar mapping access | Flat subset, not full YAML |
| [`std.json`](json.md) | `json_field`, `json_quote`, scalar encoders | Inspection plus escaped scalar serialization |
| [`std.db`](db.md) | `db_open`, `db_exec`, `db_close` | Open SQLite, execute SQL and close |
| [`std.memory`](memory.md) | `memory_alloc`, `memory_free` | Low-level allocation helpers |
| [`std.math`](math.md) | `**`, powers, roots, logarithms, trigonometry, hyperbolic, rounding, classification and special functions | Scalar `f64` mathematics; angles are radians |
| [`std.crypto`](crypto.md) | `hash_sha256`, `hmac_sha256` | Pure-N++ SHA-256 and HMAC-SHA-256; no AES or secure RNG |
| [`std.compress`](compress.md) | zlib/GZIP text compress/decompress | Optional dynamically loaded zlib; LLVM runtime; hex-encoded output |
| [`std.os`](os.md) | `args_count`, `args_get` | Command-line arguments |
| [`std.string`](string.md) | `len`, `byte_at`, `byte_len` | UTF-8 byte length and byte access |
| [`std.vec2`](vec2.md) | `Vec2`, arithmetic, dot, length, normalize, lerp, move-towards | 2D vector values |
| [`std.vec3`](vec3.md) | `Vec3`, arithmetic, dot/cross, length, normalize, lerp | 3D vector values |
| [`std.ui`](ui.md) | UIRect, row/column/grid layout, panel, button, checkbox, slider, progress | Immediate-mode UI helper module |
| [`std.engine2d`](engine2d.md) | Window, frame loop, input, primitive drawing | Core 2D runtime wrappers |
| [`std.tilemap`](tilemap.md) | Bounded grid storage, fill, count and access | Tile data for simple worlds |
| [`std.tilemap_render`](tilemap_render.md) | Viewport-aware colored tile drawing | Debug rendering for regular tilemaps |
| [`std.collision2d`](collision2d.md) | AABB/circle, tile movement, point and circle-box tests | 2D collision helpers |
| [`std.physics2d`](physics2d.md) | Gravity, jump launch, friction, velocity clamping and tilemap movement | Lightweight platformer math; not a rigid-body solver |
| [`std.animation2d`](animation2d.md) | Sprite frames, easing curves, ping-pong | Time-based animation helpers |
| [`std.sprite2d`](sprite2d.md) | Texture and sprite-sheet rendering | Sprite resources and drawing |
| [`std.camera2d`](camera2d.md) | Follow, transforms, bounds clamp and runtime camera | 2D camera helpers |
| [`std.audio2d`](audio2d.md) | Sound effects and optional music wrappers | Requires the corresponding runtime audio support |

## Import and call a function

```npp
import std.io
import std.string

fn main() {
    let name = read_line("Name: ")
    print("Hello, " + name)
    print("Byte length: " + str_i64(len(name)))
}
```

Built-ins such as `print`, `input`, `input_i64`, `file_read`, `http_get` and `sqlite_open` are provided by the compiler/runtime. Standard-library files wrap some of these with a small named API.

## Limitations

The current library does not include the larger APIs previously described in some pages, such as a full JSON object model, complete TOML/YAML parsers, a full-featured regex engine, recursive directory iterator, TCP/UDP socket types, HTTP server, WebSocket, SQL query-row abstraction, cryptographic RNG, thread/async primitives, compression, or arena/pool allocators. The pages in this section document the implemented wrappers only; use the compiler's actual built-ins and runtime sources as the source of truth for additional functionality.
