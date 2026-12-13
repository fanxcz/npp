# `std.statements`

Basic financial statements derived from a journal and a chart of accounts:
trial balance, net profit, and a balance-sheet sanity check.

| Function | Meaning |
|---|---|
| `stmt_trial(journal, chart) -> TrialBalance` | Aggregate balances by account |
| `stmt_row(trial, index) -> TrialRow` | One row |
| `stmt_net_profit(journal, chart) -> i64` | Revenue credits minus expense debits |
| `stmt_total_assets`, `stmt_total_liabilities` | Balance-sheet totals |
| `stmt_is_balanced_sheet(journal, chart) -> bool` | Assets = liabilities + equity + profit |
| `stmt_format_row(row) -> string` | Human-readable row |
| `stmt_csv_header`, `stmt_csv_row` | CSV export |
| `stmt_sum_balance`, `stmt_max_code_len` | Aggregates for layout |

These are management reports, not statutory forms. They do not produce the
Russian regulatory 1C Reports (бухгалтерский баланс, отчёт о финансовых
результатах) or tax declarations.
