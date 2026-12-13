# Standard Library

The checked-in standard library is deliberately small. Each `import std.NAME` loads the corresponding file from the installed or portable `stdlib/` directory. The current standard modules are wrappers around built-in functions; they are not a Rust-style library of rich result types, iterators or filesystem objects.

## Modules

| Module | Functions currently provided |
|---|---|
| [Overview](overview.md) | Module map and limitations |
| [std.io](io.md) | `read_line`, `read_i64`, `read_f64` |
| [std.fs](fs.md) | `fs_read`, `fs_read_checked`, `fs_write`, `fs_exists` |
| [std.net](net.md) | `http_get_text` |
| [std.json](json.md) | JSON inspection and escaped scalar serialization |
| [std.db](db.md) | `db_open`, `db_exec`, `db_close` |
| [std.memory](memory.md) | `memory_alloc`, `memory_free` |
| [std.crypto](crypto.md) | SHA-256 and HMAC-SHA-256 (pure N++) |
| [std.compress](compress.md) | Optional zlib/GZIP compression for text (LLVM runtime) |
| [std.os](os.md) | `args_count`, `args_get` |
| [std.platform](platform.md) | Host/arch detection and portable path helpers |
| [std.string](string.md) | `len`, `byte_at`, `char_count`, `valid_utf8`, … |
| [std.sys](sys.md) | `sys_exit`, `sys_beep`, console key input |
| [std.math](math.md) | Powers, roots, trigonometry, logarithms, rounding and IEEE-754 helpers |
| [std.vec2](vec2.md) | Vec2 construction and 2D vector math |
| [std.vec3](vec3.md) | Vec3 construction and 3D vector math |
| [std.collections](collections.md) | Checked integer/string lists, shuffle and pick |
| [std.map](map.md) | Open-addressing `i64 -> i64` hash map (native-safe) |
| [std.set](set.md) | `i64` set on top of `std.map` (native-safe) |
| [std.deque](deque.md) | Double-ended `i64` queue over `ilist` (native-safe) |
| [std.ui](ui.md) | Immediate-mode widgets and rectangle layout helpers |
| [std.option](option.md) | Concrete `Option` enum with checked extraction and fallback helpers |
| [std.result](result.md) | Concrete `Result` enum with checked extraction and error-text retrieval |
| [std.engine2d](engine2d.md) | Core 2D window/frame/input/drawing helpers |
| [std.tilemap](tilemap.md) | Tilemap data storage and safe access |
| [std.collision2d](collision2d.md) | AABB, circle and tilemap collision movement |
| [std.physics2d](physics2d.md) | Gravity, jump velocity, friction and tilemap movement |
| [std.tilemap_render](tilemap_render.md) | Viewport tilemap rendering |
| [std.time](time.md) | Clock, sleep and elapsed-time helpers |
| [std.random](random.md) | `rand_range`, `rand_f64`, `rand_bool`, `rand_chance` |
| [std.env](env.md) | Environment variables: `env_get`, `env_has`, `env_int` |
| [std.text](text.md) | String composition: pad, repeat, join, lines, prefix/suffix |
| [std.shell](shell.md) | Process execution: `shell_run`, `shell_output`, `shell_ok` |
| [std.animation2d](animation2d.md) | Time-based sprite frame selection |
| [std.sprite2d](sprite2d.md) | Texture and sprite-sheet drawing |
| [std.camera2d](camera2d.md) | Camera wrappers |
| [std.projectile2d](projectile2d.md) | Value-based projectile movement, gravity and hit tests |
| [std.pathfinding2d](pathfinding2d.md) | Deterministic four-way grid pathfinding |
| [std.audio2d](audio2d.md) | Optional audio wrappers |
| [std.base64](base64.md) | Strict RFC 4648 encoding/decoding for UTF-8 text (native-safe) |
| [std.uuid](uuid.md) | Version-4 UUID generation and validation (native-safe) |
| [std.datetime](datetime.md) | UTC epoch parsing, formatting and components |
| [std.particles](particles.md) | Optional particle runtime helpers |
| [std.audio](audio.md) | Optional sound and music runtime wrappers |
| [std.ecs](ecs.md) | Fixed-field 2D entity store |
| [std.image](image.md) | Texture loading, drawing and filtering |
| [std.input](input.md) | Keyboard, mouse and window-event access |
| [std.navigation](navigation.md) | Grid pathfinding facade |
| [std.noise](noise.md) | Deterministic value noise, gradient Perlin and fBm |
| [std.regex](regex.md) | Bounded byte-oriented regular-expression subset |
| [std.cli](cli.md) | Command-line arguments, flags and scalar options |
| [std.log](log.md) | Console logging levels |
| [std.process](process.md) | Shell-free process execution (LLVM runtime) |
| [std.test](test.md) | Assertion helpers for test programs |
| [std.toml](toml.md) | Flat scalar TOML configuration parsing |
| [std.yaml](yaml.md) | Flat scalar YAML mapping parsing |

## Combined example

```npp
import std.fs
import std.json
import std.io

fn main() {
    let path = "settings.json"
    if fs_exists(path) {
        let content = fs_read(path)
        let theme = json_field(content, "theme")
        print("Theme: " + theme)
    }

    let name = read_line("Your name: ")
    print("Hello, " + name)
}
```

The example expects `settings.json` to contain a simple top-level field such as `{"theme":"dark"}`. These functions return plain strings/status codes; they do not return `Result` or optional values.
