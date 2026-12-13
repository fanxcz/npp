# `std.accounts`

A chart of accounts (план счетов) for a small Russian bookkeeping system.
Accounts are identified by a numeric code and classified as asset, liability,
equity, revenue or expense. The chart is a fixed-capacity value type: mutating
functions return a new chart rather than taking a pointer.

| Kind | Constant | Debit-normal |
|---|---|---|
| Asset | 1 | yes |
| Liability | 2 | no |
| Equity | 3 | no |
| Revenue | 4 | no |
| Expense | 5 | yes |

| Function | Meaning |
|---|---|
| `acc_chart_new() -> Chart` | Empty chart |
| `acc_add(chart, code, name, kind) -> Chart` | Append or return unchanged |
| `acc_find(chart, code) -> i64` | Index or -1 |
| `acc_name`, `acc_kind`, `acc_count`, `acc_valid_code`, `acc_validate`, `acc_balance_sign`, `acc_total_by_kind` | Lookup and validation helpers |

Codes are 1 to 5 decimal digits. The chart holds at most 128 accounts; a full
chart rejects new entries. This module does not implement the full Russian
chart of accounts or any regulatory mapping.
