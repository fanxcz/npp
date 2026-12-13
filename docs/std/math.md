# `std.math`

Import `std.math` for scalar helpers shared by gameplay and simulations.
N++ also provides floating-point math built-ins that can be called directly
from any module; they do not require a separate import:

- `sqrt(x)`, `sin(x)`, `cos(x)`, and `tan(x)` accept and return `f64`.
- `atan2(y, x)` returns the angle in radians using the conventional
  two-argument arctangent order.
- `floor(x)` and `ceil(x)` return rounded `f64` values. Use
  `math_floor(x)` when you specifically need an `i64` rounded down.
- `pow(base, exponent)` calculates a floating-point power.

Angles are in radians. The core `sqrt`, `sin`, `cos`, `tan`, `atan2`,
`floor`, `ceil` and `pow` helpers are available to the LLVM and built-in
native backends. The `**` operator is supported by the interpreter, VM, LLVM
backend and built-in native backend. The extended functions listed below are
available through the interpreter, VM, LLVM backend and interactive REPL; the
built-in native backend does not yet emit every extended math call.

- `math_clamp(value, minimum, maximum) -> f64`: clamps to the inclusive bounds; reversed bounds are normalized.
- `math_min(a, b) -> f64` and `math_max(a, b) -> f64`.
- `math_floor(value) -> i64`: rounds toward negative infinity, including negative fractional values.
- `math_lerp(start, finish, amount) -> f64`: interpolation with amount clamped to 0–1.
- `math_approach(value, target, amount) -> f64`: moves toward the target without stepping past it; negative amount leaves the value unchanged.
- `math_sign(value) -> f64`: returns -1, 0 or 1.
- `math_sin(radians)`, `math_cos(radians)`, `math_tan(radians)`,
  `math_atan2(y, x)`, and `math_pow(base, exponent)` are namespaced wrappers
  around the core floating-point built-ins.
- `math_floor_f64(value)` and `math_ceil_f64(value)` return rounded
  `f64` values; `math_floor(value)` retains its existing `i64` result.

```npp
import std.math

fn main() {
    let dt = math_clamp(0.08, 0.0, 0.05)
    let next = math_approach(3.0, 10.0, 1.5)
    print(dt)
    print(next)
}
```

The module operates on `f64` values and does not currently define vector, matrix or random-number types.


## Extended mathematics

The built-in functions are also exposed through `std.math` wrappers:

| Category | Functions |
|---|---|
| Powers and roots | `pow`, `math_square`, `math_cube`, `sqrt`, `cbrt` |
| Exponential and logarithms | `exp`, `exp2`, `ln` (natural log), `log2`, `log10`, `math_log` wrapper |
| Trigonometry | `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2` |
| Hyperbolic | `sinh`, `cosh`, `tanh`, `asinh`, `acosh`, `atanh` |
| Rounding | `floor`, `ceil`, `trunc`, `round` |
| Remainder and distance | `fmod`, `remainder`, `hypot`, `copysign`, `nextafter` |
| Advanced | `fma`, `erf`, `erfc`, `tgamma`, `lgamma` |
| Classification | `is_nan`, `is_finite`, `is_infinite`, `signbit` |

`**` is the exponentiation operator. It binds more tightly than
multiplication and is right-associative: `2 ** 3 ** 2` means
`2 ** (3 ** 2)`. Exponentiation returns `f64`, including for integer
literals. Unary minus is evaluated outside exponentiation, so `-2 ** 2`
means `-(2 ** 2)`; use `(-2) ** 2` for a negative base.

Angles are in radians. Use `math_degrees` and `math_radians` to convert.
`round` uses halfway-away-from-zero semantics. `sqrt`, logarithms, inverse
trigonometric functions, and gamma functions follow the host C++ math-library
domain rules, returning NaN or infinity where the platform's IEEE-754 math
library does so.
