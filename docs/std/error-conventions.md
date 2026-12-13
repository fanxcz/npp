# Error conventions for the standard library

This page defines the target contract for `std.*` modules. It is a migration
specification: modules that still use sentinel values are documented as such in
their individual pages and will be converted as generic `Result<T, E>` support
lands.

## Rules

1. **Typed failure.** An operation that can fail returns a value that
   distinguishes success from failure. The target form is `Result<T, E>` with
   a module-specific error enum. A sentinel such as `-1`, `""`, or an empty
   body is not a valid failure signal in new APIs.
2. **No hidden failures.** An API must not report success for a failed
   operation. In particular an empty HTTP body is not the same as a failed
   request; the status and transport error are separate outputs.
3. **Bounded input.** JSON, network, and file readers must enforce size,
   nesting, and length limits. Malformed untrusted input returns a typed error
   and never drives an unchecked allocation.
4. **Explicit cleanup.** Handles, channels, arenas, and file-like resources
   have a documented release function. `defer` may be used on the LLVM backend;
   the native backend rejects it with `NX3001`.
5. **Documented per function.** Every public function page states inputs,
   outputs, ownership expectations, failure value, and platform/backend
   limits, with at least one positive and one negative example.
6. **Backend note.** If a module is unavailable on the builtin native backend,
   the page says so and names the exact diagnostic (`NX3001`).

## Status

`std.option` and `std.result` currently provide concrete helper enums rather
than generic types. The conversion of `std.fs`, `std.json`, `std.net`, and
`std.db` to typed results is tracked in
[the roadmap](../development/roadmap.md) and is not yet complete.
