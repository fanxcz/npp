# std.test

Small assertion helpers for executable tests and examples.

| Function | Description |
|---|---|
| test_assert(condition, label) | Boolean assertion |
| test_assert_true(actual, label) | Asserts true |
| test_assert_false(actual, label) | Asserts false |
| test_assert_i64(actual, expected, label) | Integer equality |
| test_assert_string(actual, expected, label) | String equality |

Every function returns true when the assertion passes. A failure prints one
[FAIL] line and returns false. Callers can combine the returned values to
choose the final process exit status.

Example:

```npp
import std.test

fn main() {
    let mut ok = true
    if ! test_assert_i64(2 + 2, 4, "addition") { ok = false }
    if ! test_assert_string("N++", "N++", "language name") { ok = false }
    if ! ok { exit(1) }
    print("tests passed")
}
```

The module does not include a test discovery runner, fixtures, mocks or
automatic process exit.
