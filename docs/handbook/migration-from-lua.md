# Migrating from Lua

N++ began as an attempt to replace Lua game scripts with a language that catches type mistakes before a frame runs. Both languages can sit inside a host program, but they make different trade-offs. Lua gives you dynamic tables, metatables and tiny scripts; N++ gives you declared types, structs and a choice of interpreter, VM or native compilation. This page maps common Lua patterns onto the N++ constructs that exist today and ends with a ported game script and a migration checklist.

The most important mental change is that values have one declared shape. A Lua table can be a record, an array, a map or all three at once. In N++ you choose between a struct, a fixed array, a growable list handle or the `i64`-keyed map in `std.map`.

## Side-by-side mapping

| Lua | N++ | Note |
|---|---|---|
| `local x = 1` | `let x = 1` | N++ bindings are immutable by default |
| `x = x + 1` on a local | `let mut x = 1; x = x + 1` | Mutation must be declared |
| `nil` | No null literal | Use a concrete enum, a boolean status or a checked helper |
| `42`, `3.5` | `i64`, `f64`, plus fixed widths | Numeric types do not convert implicitly |
| `t = { x = 1, y = 2 }` | `struct Point { x: i64 y: i64 }`, `Point { x: 1, y: 2 }` | Structs are copied on assignment |
| `t = { 10, 20, 30 }` | `[i64; 3]`, or `int_list_*` handles | Fixed arrays need a compile-time length |
| `t[key] = value` with string keys | `std.map` `IntMap` | Keys and values are `i64` only |
| `function f(a) return a + 1 end` | `fn f(a: i64) -> i64 { return a + 1 }` | Explicit return type and `return` |
| `require "mod"` | `import "mod.npp"`, `import std.io` | Source composition, not a module system |
| `if x then ... elseif y then ... end` | `if x { } else if y { }` | Braces instead of `end` |
| `for i = 1, 3 do` | `for i in 0..3` | Ranges are half-open; both bounds are `i64` |
| `for _, v in ipairs(t) do` | `for v in values { }` | Iterates a fixed array or slice |
| `pcall`, `error` | No exception syntax | Checked helpers, payload enums, `?` on LLVM |
| Metatables and methods | None | Write top-level functions taking the struct |
| `#s` / `s:len()` | `len(s)`, `chars(s)` | `len` counts bytes, `chars` counts code points |
| `math.random(a, b)` | `random_i64(a, b)` | Inclusive bounds; not cryptographically secure |

## Types and values

N++ has signed and unsigned fixed-width integers, `f32`/`f64`, `bool`, `string`, pointers, fixed arrays, read-only slices, structs and enums. A literal can take the expected numeric type when it is representable; otherwise the compiler reports an error. Formatting values into messages is explicit.

```npp
fn describe(hp: i64, speed: f64) -> string {
    return "hp=" + str_i64(hp) + " speed=" + str_f64(speed)
}

fn main() {
    let mut hp: i64 = 100
    let speed: f64 = 3.5
    hp = hp - 10
    print(describe(hp, speed))
}
```

Strings are UTF-8 bytes with a NUL terminator. `len` and `byte_at` work in bytes; `chars` and `char_at` work in code points. Lua's `#s` therefore maps to `len(s)` only when the string is ASCII. The detailed rules are in [types](../language/types.md).

## Replacing tables with the right container

A table used as a record becomes a struct. A table used as an array becomes a fixed array when the length is known, or a list handle when it must grow. The list API uses opaque integer handles and returns `false` on invalid handles, invalid indexes or allocation failure; output parameters are unchanged on failure.

```npp
import std.map

struct Enemy {
    x: f64
    y: f64
    hp: i64
}

fn main() {
    let mut scores = map_new()
    scores = map_set(scores, 1, 100)
    scores = map_set(scores, 2, 250)

    let mut best: i64 = 0
    if map_get(scores, 2, &best) {
        print(best)
    }
    map_free(scores)

    let boss = Enemy { x: 40.0, y: 120.0, hp: 3 }
    print(boss.hp)
}
```

`map_set` returns the map because insertion may rehash it, so assign the result back. `IntMap` is an `i64`-to-`i64` table built on list handles; string keys and mixed value types are not available. Struct assignment copies all fields, while map and list handles are shared references held in plain integers. Do not do arithmetic on handles or use them after freeing them. See [std.map](../std/map.md) and [std.collections](../std/collections.md).

## Functions, modules and host calls

Functions are top-level and named. There are no closures, function values, overloads or `impl` blocks. A helper that acts on a struct takes the struct as a parameter and returns a new one, which fits the value-copy semantics. Imports load source files: `import std.fs` loads `stdlib/fs.npp`, and a quoted path such as `import "helpers.npp"` loads a local file. Imported names are called directly, so use `fs_read(path)`, not `fs.read(path)`. Circular imports are rejected; see [modules](../language/modules.md).

Host functions come from a declaration rather than a Lua registry lookup:

```npp
extern "C" fn log(text: string) -> i64

fn main() {
    log("script started")
}
```

The declaration only describes the signature. The embedding host must register a function with that name before the call, using the C API described in [embedding](../embedding.md). The native backend rejects `extern`; use the LLVM path or an embedded run for such scripts.

## Error handling

Lua scripts often wrap risky calls in `pcall` and pass error strings around. N++ has no exception syntax. Runtime wrappers return status values: `file_read_checked(path, &out) -> bool` distinguishes a failed read from a legitimately empty file, and helpers such as `result_try_error(value, &out)` copy an error string only for an `Err`. Concrete enums with one scalar payload give you a typed alternative, and the LLVM backend supports `?` when the function returns the same enum type. `defer` schedules cleanup on normal exits but is rejected by the native backend; see [error handling](../language/error-handling.md).

```npp
enum ParseResult {
    Ok(i64),
    Err(string)
}

fn parse_value(text: string) -> ParseResult {
    if text == "" {
        return ParseResult::Err("empty input")
    }
    return ParseResult::Ok(12)
}

fn main() {
    let result = parse_value("12")
    match result {
        ParseResult::Ok(value) => { print(value) }
        ParseResult::Err(message) => { print(message) }
    }
}
```

## Embedding differences

A Lua host pushes arguments onto a stack, calls `lua_pcall`, then pops results. The N++ C API is a small set of named functions around an `NppEmbed*` VM: `npp_embed_new`, `npp_embed_load`, `npp_embed_register`, `npp_embed_call`, `npp_embed_set_budget`, `npp_embed_reload` and `npp_embed_free`. Values are tagged `NppValue` records with `kind`, `i`, `f` and `s` fields, instead of a stack of arbitrary Lua values.

A host function takes `NppValue* args, int argc, void* user` and returns an `NppValue`. The script must still declare the function as `extern "C"`. Loading runs the lexer, parser and semantic analyzer; a runtime error appears only when a function is called. `npp_embed_call` returns 0 on success and 1 on failure, with the message in `npp_embed_error`. `npp_embed_reload` rebuilds the program and interpreter: registered native functions and the budget are reapplied, but globals are not carried over, so keep important state in the host. There is no built-in time or random source inside the embedded interpreter unless the host registers one.

## A ported game script

The N++ version declares the player shape once and passes it through an update function. It moves a rectangle and counts SPACE presses.

```npp
import std.engine2d

struct Player {
    x: f64
    y: f64
    held: i64
}

fn update(player: Player, dt: f64) -> Player {
    let mut next = player
    if engine2d_key_down("A") { next.x = next.x - 200.0 * dt }
    if engine2d_key_down("D") { next.x = next.x + 200.0 * dt }
    if engine2d_key_down("SPACE") { next.held = next.held + 1 }
    return next
}

fn main() {
    if !engine2d_init(800, 600, "Ported game") { return }
    let mut hero = Player { x: 100.0, y: 280.0, held: 0 }

    while !engine2d_should_close() && !engine2d_key_down("ESC") {
        engine2d_begin_frame(0.05, 0.06, 0.09, 1.0)
        hero = update(hero, engine2d_delta_time())
        engine2d_draw_rect(hero.x, hero.y, 40.0, 40.0, 0.2, 0.8, 0.9, 1.0)
        engine2d_draw_text(20.0, 20.0, 1.8, "Held: " + str_i64(hero.held),
                           1.0, 1.0, 1.0, 1.0)
        engine2d_end_frame()
    }
    engine2d_shutdown()
}
```

Graphics require the LLVM path and SDL runtime libraries; the built-in native backend does not implement the `gfx_*` builtins. A window loop exits only because the condition checks the close flag and ESC, so keep that check when you port a Lua callback-based loop. See [mode-matrix](../mode-matrix.md) for the modes in which the shipped examples run.

## Migration checklist

1. Decide which tables are records, arrays, lists or maps before translating code.
2. Add types to every function signature and remove implicit numeric conversions by inserting `to_i64`, `to_f64` or explicit typed literals.
3. Replace `nil` checks with a boolean status, a checked helper or an enum with a payload.
4. Convert `ipairs` loops to `for value in array` or half-open ranges.
5. Replace metatable methods with top-level functions taking a struct.
6. Replace `pcall` with checked return values and `match` over concrete enums.
7. Register host functions in the embedding layer and declare them with `extern "C"` in source.
8. Add an instruction budget to untrusted scripts in the host; the CLI interpreter has no default limit.
9. Run `npp check`, then compare the ported program in the tree interpreter, VM and compiled mode.
10. Move host-owned state out of script globals, because `npp_embed_reload` starts a fresh interpreter.
