# `std.assets`

Fixed-asset register with straight-line and declining-balance depreciation.
Cost and residual value are integer kopeks; months are integers.

| Function | Meaning |
|---|---|
| `asset_new() -> AssetBook` | Empty register |
| `asset_add(book, id, name, cost, months) -> AssetBook` | Register an asset |
| `asset_find(book, id) -> i64` | Index or -1 |
| `asset_straight_line(asset) -> i64` | Monthly charge |
| `asset_declining(asset, rate_percent) -> i64` | Monthly declining charge |
| `asset_depreciate(book, id) -> AssetBook` | Apply one month |
| `asset_book_value`, `asset_total_cost`, `asset_total_value`, `asset_is_done` | Inspection |
| `asset_csv_header`, `asset_csv_row` | Export |

No tax-specific depreciation groups, revaluation rules, or disposal gains are
modelled. The register holds at most 64 assets.
