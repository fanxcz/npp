# `std.random`

`stdlib/random.npp` wraps the `random_i64` builtin with friendlier helpers.
The generator is not cryptographically secure; do not use it for tokens,
keys or security-sensitive values.

| Function | Description |
|---|---|
| `rand_range(min: i64, max: i64) -> i64` | Inclusive random integer in `[min, max]` |
| `rand_int(max: i64) -> i64` | Random integer in `[0, max]` |
| `rand_f64() -> f64` | Random float in `[0.0, 1.0)` |
| `rand_bool() -> bool` | Random `true`/`false` |
| `rand_chance(percent: i64) -> bool` | `true` with `percent`% probability (1–100) |
| `rand_seeded_hash(seed, counter) -> i64` | Deterministic 31-bit value for a seed/counter pair |
| `rand_seeded_f64(seed, counter) -> f64` | Deterministic float in `[0.0, 1.0)` |
| `rand_seeded_bool(seed, counter) -> bool` | Deterministic boolean |
| `rand_seeded_range(seed, counter, min, max) -> i64` | Deterministic inclusive integer range; modulo bias applies |

## Example

```npp
import std.random

fn main() {
    let roll = rand_range(1, 6)
    print("d6 roll: " + str_i64(roll))

    if rand_chance(50) {
        print("coin flip: heads")
    } else {
        print("coin flip: tails")
    }
}
```

## Deterministic generation

The `rand_seeded_*` functions are stateless: the same seed and counter always
produce the same result. This is useful for reproducible procedural generation,
replays and tests. The output is a 31-bit non-cryptographic hash; range reduction
uses modulo and can have a small statistical bias. Requested inclusive spans
must fit in a positive signed 64-bit integer.
