# `std.periods`

Fiscal periods for monthly books. A period is a year/month pair with a stable
`YYYY-MM` label. Lists have a fixed capacity of 48 periods (four years).

| Function | Meaning |
|---|---|
| `per_make(year, month) -> Period` | Construct a period |
| `per_label(p) -> string` | `2026-01` |
| `per_valid(p) -> bool` | Year and month in range |
| `per_add(list, year, month) -> PeriodList` | Append a period |
| `per_find(list, year, month) -> i64` | Index or -1 |
| `per_next`, `per_prev`, `per_is_before`, `per_is_after`, `per_same` | Comparisons |
| `per_sort(list) -> PeriodList` | Insertion sort |
| `per_quarter(p) -> i64` | 1 to 4 |

The module is intentionally small: it does not know about tax-period rules,
leap-year adjustments beyond calendar months, or non-Gregorian calendars.
