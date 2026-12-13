# `std.vat`

A small VAT (НДС) book with output and input lines at 20%, 10% or 0%. Amounts
are integer kopeks; VAT is computed with integer arithmetic and rounded half
away from zero by `std.money`.

| Function | Meaning |
|---|---|
| `vat_new() -> VatBook` | Empty book |
| `vat_output(book, base, rate, period) -> VatBook` | Add output VAT line |
| `vat_input(book, base, rate, period) -> VatBook` | Add input VAT line |
| `vat_amount(base, rate) -> i64` | VAT for one base |
| `vat_output_total`, `vat_input_total`, `vat_due`, `vat_base_total` | Period totals |
| `vat_line`, `vat_count`, `vat_validate` | Inspection |
| `vat_csv_header`, `vat_csv_row` | Export |

The book does not track invoice numbers, tax IDs, deduction rules, or the
declaration form. It is a computation layer for an application that owns
those responsibilities.
