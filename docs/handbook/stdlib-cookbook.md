# Standard Library Cookbook

The checked-in standard library is a set of small N++ wrapper modules in `stdlib/`. Importing `std.fs` gives you plain functions such as `fs_read`; it does not create an object with methods. Most wrappers return a string, an `i64` status, a boolean or an opaque handle rather than a typed error. This cookbook uses only names that exist in `stdlib/*.npp` and are documented under [standard library](../std/index.md).

## Backend support at a glance

| Group | Modules | Notes |
|---|---|---|
| Pure N++ | `json`, `crypto`, `base64`, `uuid`, `datetime`, `option`, `result`, `map`, `set`, `deque`, `text`, `string`, `math`, `collections` | Implemented with language builtins; current parity report lists them as native-safe |
| Runtime wrappers | `io`, `fs`, `os`, `env`, `sys`, `random`, `time`, `memory`, `vec2`, `vec3`, `tilemap`, `physics2d`, `collision2d`, `animation2d` | Native support depends on documented builtins; verify with `npp check --backend native` |
| Host-dependent | `net`, `db`, `shell`, `engine2d`, `sprite2d`, `ui`, `camera2d`, `tilemap_render`, `audio2d` | Need LLVM path plus `curl`, SQLite, SDL2 or other host libraries |

The [backend support matrix](../backend-support-matrix.md) is updated per release. When a wrapper works only through the LLVM path, use `--backend llvm` explicitly instead of relying on automatic selection.

## Read a settings file and inspect JSON

`std.fs` and `std.json` are pure N++. Use the checked read when an empty file must not look like a failed read, and check the field type to distinguish a missing key from an empty string.

```npp
import std.fs
import std.json

fn main() {
    let path = "settings.json"
    let mut text = ""
    if !fs_read_checked(path, &text) {
        print("Missing or unreadable: " + path)
        return
    }
    if !json_is_valid(text) {
        print("Invalid JSON")
        return
    }

    let kind = json_value_type(text, "theme")
    if kind == "missing" {
        print("No theme field")
    } else {
        print(json_field(text, "theme"))
    }

    let n = json_array_length(text, "items")
    if n > 1 {
        print(json_array_item(text, "items", 1))
    }

    let rc = fs_write("copy.json", text)
    print("write status: " + str_i64(rc))
}
```

`json_field` looks for root-level keys, keeps duplicate-key behavior simple, and does not serialize or mutate JSON. For a configuration file that is fine; for untrusted deeply nested data, add your own size limits. See [std.json](../std/json.md) and [std.fs](../std/fs.md).

## Fetch text over HTTP

`http_get_text` calls the host `curl` executable with a 15-second timeout and a 16 MiB capture limit. An empty string means either a failed request or an empty body; the API cannot tell you which.

```npp
import std.net

fn main() {
    let body = http_get_text("https://example.com/")
    if body == "" {
        print("Request failed or response was empty")
        return
    }
    print(body)
}
```

This module is host-dependent and LLVM-only. Do not build it with `--backend native`, and do not assume it exposes status codes, headers or POST requests.

## Hash a string with SHA-256

```npp
import std.crypto

fn main() {
    let digest = hash_sha256("N++")
    print(digest)
    print(hash_sha256(""))
}
```

`hash_sha256` is implemented in pure N++ and returns 64 lowercase hexadecimal characters. Direct `sha256(...)` calls are lowered to the same helper on the native backend. It hashes string bytes, has no streaming mode, and is not a password-storage algorithm; use a dedicated password hash for credentials. See [std.crypto](../std/crypto.md).

## Time stamps, sleeps and UTC dates

`time_now_ms` uses an unspecified epoch, so only differences are meaningful. `std.datetime` converts epoch milliseconds to UTC text and is pure N++.

```npp
import std.time
import std.datetime

fn main() {
    let start = time_now_ms()
    time_sleep_ms(250)
    print("elapsed ms: " + str_i64(time_elapsed_ms(start)))
    print("elapsed s:  " + str_f64(time_seconds_elapsed(start)))
    print(datetime_format(start))
    print(datetime_now())
    print("weekday: " + str_i64(datetime_weekday(start)))
}
```

## Random values, lists and joined text

Collections are opaque integer handles. Release them with `dispose` and `defer` where cleanup applies. The list helpers are checked: failed operations leave output parameters unchanged.

```npp
import std.collections
import std.random
import std.text

fn main() {
    let names = string_list_new()
    defer string_list_dispose(names)
    string_list_push(names, "alpha")
    string_list_push(names, "beta")
    string_list_push(names, "gamma")
    string_list_shuffle(names)

    let mut pick = ""
    if string_list_pick(names, &pick) {
        print(text_upper(pick))
    }
    print(text_join(names, ", "))
    print("d6: " + str_i64(rand_range(1, 6)))
    if rand_chance(25) {
        print("rare event")
    }
}
```

`rand_range` and `rand_chance` are not cryptographically secure. For identifiers that only need uniqueness, see the UUID recipe below. Details are in [std.collections](../std/collections.md) and [std.text](../std/text.md).

## Maps, sets and deques

`IntMap` and the integer set store `i64` keys and values. Because the struct is passed by value, assign the result of `map_set` and `int_set_add` back to the variable.

```npp
import std.map
import std.set
import std.deque

fn main() {
    let mut counts = map_new()
    counts = map_set(counts, 7, 1)
    counts = map_set(counts, 7, 2)
    let mut value: i64 = 0
    if map_get(counts, 7, &value) {
        print(value)
    }
    map_free(counts)

    let mut seen = int_set_new()
    seen = int_set_add(seen, 7)
    seen = int_set_add(seen, 7)
    print(int_set_contains(seen, 7))
    print(int_set_len(seen))
    int_set_free(seen)

    let queue = deque_new()
    deque_push_back(queue, 10)
    deque_push_front(queue, 5)
    if deque_pop_back(queue, &value) {
        print(value)
    }
    deque_free(queue)
}
```

`deque_push_front` and `deque_pop_front` shift elements, so prefer back operations for a simple queue. See [std.map](../std/map.md) and [std.deque](../std/deque.md).

## Strings and scalar math

Most string work uses `string.*` builtins directly, while `std.string` adds code-point helpers. `std.math` works on `f64` and takes angles in radians.

```npp
import std.string
import std.math

fn main() {
    let s = string.trim("  npp  ")
    print(s)
    print(str_i64(len(s)))
    print(str_i64(char_count("N++")))
    print(str_i64(string.split_count("a,b,c", ",")))
    print(string.split_at("a,b,c", ",", 2))

    let dt = math_clamp(0.08, 0.0, 0.05)
    print(dt)
    print(math_floor(3.8))
    print(math_approach(3.0, 10.0, 1.5))
}
```

`len` counts UTF-8 bytes; `char_count` counts code points. There is no regular expression engine or string builder. See [std.string](../std/string.md) and [std.math](../std/math.md).

## Environment, arguments and checked values

This program combines process configuration with the concrete `Option` and `Result` enums. Prefer `option_try_unwrap` and `result_try_error` over the legacy unwrap helpers when zero is a valid payload.

```npp
import std.env
import std.os
import std.option
import std.result

fn main() {
    let workers = env_int("NPP_WORKERS", 4)
    print("workers: " + str_i64(workers))
    if env_has("HOME") {
        print(env_get("HOME"))
    }
    print("args: " + str_i64(args_count()))

    let maybe = option_some(0)
    let mut value: i64 = -1
    if option_try_unwrap(maybe, &value) {
        print(value)
    }

    let bad = result_err("no config")
    let mut message = ""
    if result_try_error(bad, &message) {
        print(message)
    }
}
```

`args_get(0)` is the first user argument, not the executable path. `env_int` accepts optional leading `-` and ASCII digits only. See [std.env](../std/env.md), [std.os](../std/os.md) and [error handling](../language/error-handling.md).

## Encoding and identifiers

```npp
import std.base64
import std.uuid

fn main() {
    let token = base64_encode("hello")
    print(token)
    print(base64_valid(token))
    let id = uuid_v4()
    print(id)
    print(uuid_valid(id))
}
```

Both modules are pure N++ and run on the built-in backend. `uuid_v4` draws from `random_i64`, so it is suitable for non-security identifiers, not secrets.

## Choosing a failure convention

| API | Failure signal | Safer alternative |
|---|---|---|
| `fs_read` / `file_read` | Empty string, also valid for an empty file | `fs_read_checked(path, &out)` |
| `fs_write` / `file_write` | Negative status; zero means success | Check the returned code |
| `http_get_text` | Empty string for failure or empty body | None in the current API |
| `db_open` | Handle `0` | Check before `db_exec` |
| `json_field` | Empty string for a missing key | `json_value_type` first |
| `string_list_pick` | `false` when empty | Check the boolean result |

These conventions differ by module; there is no universal error type. Read the per-module page before wiring a wrapper into error paths, and verify backend support with `npp check --backend native` when the built-in emitter matters.
