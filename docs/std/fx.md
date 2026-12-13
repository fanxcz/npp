# `std.fx`

Multi-currency conversion with caller-supplied rates in basis points
(10000 = 1.0000). The caller owns rate sourcing and freshness.

| Function | Meaning |
|---|---|
| `fx_new() -> FxBook` | Empty rate book |
| `fx_put(book, code, rate_bp) -> FxBook` | Insert or update |
| `fx_rate(book, code) -> i64` | Rate, 10000 when absent |
| `fx_convert(amount, rate_bp) -> i64` | Convert with integer half-up rounding |
| `fx_revalue(amount, old_rate, new_rate) -> i64` | Revaluation delta |
| `fx_has`, `fx_count`, `fx_code`, `fx_validate` | Inspection |
| `fx_csv_header`, `fx_csv_row` | Export |

The module does not fetch market rates, maintain cross rates, or implement
any accounting policy for translation differences.
