# `std.money`

Money values are integers in kopeks (1 ruble = 100 kopeks). Keeping money as
`i64` avoids the rounding drift of binary floating point. Use `money_format`
only at the presentation boundary.

| Function | Meaning |
|---|---|
| `money_abs(v: i64) -> i64` | Absolute value |
| `money_sign(v: i64) -> i64` | -1, 0 or 1 |
| `money_format(v: i64) -> string` | `1234,56` or `-12,30` without grouping |
| `money_add(a, b, out: *i64) -> bool` | Checked addition; false on overflow |
| `money_percent(v, rate) -> i64` | Whole-percent amount, rounded half away from zero |

```npp
import std.money

fn main() {
    print(money_format(123456))          // 1234,56
    print(money_format(money_percent(10000, 20))) // 20,00
}
```

The module deliberately avoids `to_i64` and `to_f64` so it runs unchanged in
the compiler, interpreter, VM and JIT modes. Callers convert external decimal
input at the boundary, before passing values into a ledger.
