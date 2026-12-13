# `std.ledger`

Double-entry journal with fixed capacity (256 postings). Every posting debits
one account and credits another with the same amount in kopeks. The journal is
a value: `led_post` returns a new journal instead of mutating through a
pointer.

| Function | Meaning |
|---|---|
| `led_new() -> Journal` | Empty journal |
| `led_post(j, period, debit_code, credit_code, amount, comment) -> Journal` | Add a balanced posting |
| `led_count`, `led_get`, `led_total`, `led_find` | Inspection |
| `led_debit_sum`, `led_credit_sum`, `led_balance` | Account activity |
| `led_turnover(j, code, &debit, &credit) -> bool` | Debit and credit turnover |
| `led_is_balanced(j) -> bool` | Total debits equal total credits |
| `led_sum_period(j, period) -> i64` | Postings in one period |
| `led_validate(j) -> bool` | Structural validation |

A posting with a non-positive amount, identical debit and credit account, or
an empty journal slot is rejected by returning the input unchanged. Callers
should check the returned journal's count to detect rejection.
