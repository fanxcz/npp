# Accounting library

N++ ships a small accounting and finance library in `stdlib/`. It is built for
one thing: deterministic, testable arithmetic that runs unchanged in the
compiler, interpreter, VM and JIT modes. This chapter explains what it covers,
what it deliberately does not cover, and how the pieces fit together.

## Scope, honestly

The library is **not a replacement for 1C**. It does not produce Russian
statutory forms, tax declarations, payroll documents, invoices, or an audit
trail. It has no persistence, document workflow, approvals, role model or
multi-user locking. What it provides is the calculation layer that an
application would own itself:

- money as integer kopeks;
- a chart of accounts and fiscal periods;
- a double-entry journal;
- a trial balance and basic management figures;
- VAT, fixed-asset depreciation and currency conversion;
- CSV and plain-text report rows.

Everything is a fixed-capacity value type. Mutating functions return a new
value: write `chart = acc_add(chart, ...)` rather than expecting in-place
change. Capacities are explicit (128 accounts, 256 journal lines, 128 VAT
lines, 64 assets, 32 currencies) so the whole library works on the stack VM
without a growable struct container.

## Money first

`std.money` stores amounts as `i64` kopeks. One ruble is 100 kopeks, so 12 345,56
is `123456`. Never do ledger arithmetic in `f64`; convert external decimal
input at the boundary and format only at the presentation boundary.

```npp
import std.money

fn main() {
    print(money_format(123456))                  // 1234,56
    print(money_format(money_percent(10000, 20))) // 20,00
}
```

`money_add` reports overflow through a boolean and an output pointer.
`money_percent` rounds half away from zero with integer arithmetic.

## The chart of accounts and periods

`std.accounts` models a Russian-style plan schetov: numeric codes (1 to 5
digits), names and five kinds — asset, liability, equity, revenue and expense.
Assets and expenses are debit-normal; the other three are credit-normal.
`acc_balance_sign(kind)` returns +1 or -1, which keeps signed balance math
explicit.

```npp
import std.accounts

fn main() {
    let mut chart = acc_chart_new()
    chart = acc_add(chart, "50", "Cash", acc_kind_asset())
    chart = acc_add(chart, "90", "Sales", acc_kind_revenue())
    print(acc_name(chart, "90"))                 // Sales
}
```

`std.periods` supplies year/month periods with a `YYYY-MM` label, ordering,
insertion sort and a 48-entry bounded list. It does not know tax-period rules.

## Double-entry journal

`std.ledger` stores one debit line and one credit line per posting. A posting
is rejected (the input journal is returned unchanged) when the amount is not
positive, the debit and credit codes are the same, the comment is empty, or
the journal is full.

```npp
import std.ledger

fn main() {
    let mut j = led_new()
    j = led_post(j, 1, 50, 90, 10000, "sale")
    print(str_bool(led_is_balanced(j)))          // true
}
```

`led_debit_sum`, `led_credit_sum`, `led_balance` and `led_turnover` aggregate by
account code. Codes are numeric here; use `acc_code_number` to bridge from the
text codes in the chart.

## Trial balance and statements

`std.statements` builds a trial balance from a journal and a chart, one row per
live account, with debit turnover, credit turnover and the signed balance.
It also computes net profit, asset and liability totals, and a simple
balance-sheet sanity check.

```npp
import std.accounts
import std.ledger
import std.statements

fn main() {
    let mut chart = acc_chart_new()
    chart = acc_add(chart, "50", "Cash", acc_kind_asset())
    chart = acc_add(chart, "90", "Sales", acc_kind_revenue())
    let mut j = led_new()
    j = led_post(j, 1, 50, 90, 10000, "sale")
    let trial = stmt_trial(j, chart)
    print(stmt_format(trial))
}
```

`stmt_csv_header`, `stmt_csv_row` and `stmt_csv` export the same rows for a
spreadsheet. These are management reports, not the regulatory balance sheet.

## VAT, assets and currency

`std.vat` computes output and input VAT at 20%, 10% or 0%. It stores bases and
rates, not invoices, and exports a simple CSV. `vat_due` is output VAT minus
input VAT.

`std.assets` registers fixed assets and applies straight-line depreciation.
The last month takes the remaining residual so no fractional kopek is left.
`asset_declining` is available for an alternative policy chosen by the caller.

`std.fx` converts kopeks with integer basis-point rates supplied by the
caller (10000 = 1.0000) and rounds half up. It does not fetch rates or decide
accounting policy for translation differences.

## Running and testing

The end-to-end fixture is `tests/accounting_smoke.npp`. It imports all eight
modules and prints a deterministic report. Register it with:

```bash
ctest --test-dir build -R npp_accounting_smoke --output-on-failure
```

The runner checks the VM and tree interpreter, then compiles the same source
with the native and LLVM backends and compares stdout. If all four agree, the
library is behaving as a shared contract.

## Writing your own reports

1. Keep money in `i64` kopeks from the first input boundary.
2. Pass structs by value and assign back every mutating helper's result.
3. Use `str_i64`, `money_format` and explicit `let s: string = "..."` when
   building text; string equality and concatenation work in every mode.
4. Avoid `>`, `>=`, `<=`, `!=`, `&&` and `||` in library code intended for the
   VM. Use `<`, `==`, `!(a < b)` and nested conditionals.
5. Avoid member access on a function-call result (`f(x).field`). Assign the
   result to a local first; the LLVM backend needs an addressable base.

The limitation list is a property of the current compiler, not of accounting.
As the language grows, these modules can be widened without changing their
public function names.
