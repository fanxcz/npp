# Defined and undefined behavior

This page is the normative contract for behavior shared by the LLVM and builtin
native backends. A construct that is not described here is not a stable part of
the language contract. Where the backends differ, the difference is a backend
capability error (`NX3001`), not silently different program behavior.

## Integer arithmetic

- All signed integer types (`i8`, `i16`, `i32`, `i64`) use two's complement
  representation. Integer literals are contextual: an unsuffixed integer in a
  position expecting an integer type is checked against that type's range.
- Arithmetic on fixed-width integers wraps modulo 2^N. Division and remainder
  by zero, and division of the minimum signed value by -1, are erroneous
  operations: the compiler rejects constant cases and the runtime reports a
  bounded diagnostic rather than executing the hardware trap.
- Conversions between integer types are explicit (`to_i64`, `to_f64`, and the
  corresponding narrowing helpers). Narrowing truncates and is never implicit.
- `checked_*` builtins (where available) return a typed error instead of
  wrapping. Prefer them at external input boundaries.

## Floating point

- `f32` and `f64` follow IEEE-754 semantics with round-to-nearest-even.
  `f32` literals are rounded to single precision before use; both backends
  produce bit-identical results for the documented scalar operations.
- No fast-math transformations are enabled. NaN and infinity propagate by the
  IEEE-754 rules; a program that branches on NaN must not assume an ordering.
- Formatting uses shortest round-trip decimal for both widths.

## Bounds, slices, and pointers

- Array indexing and slice indexing are bounds-checked. An out-of-range
  constant is a semantic error; a dynamic out-of-range index produces a
  bounded runtime diagnostic and never reads past the storage.
- A slice `[]T` is a non-owning view with explicit length. It never extends the
  lifetime of its source. A read-only slice cannot be written through.
- Raw pointers (`*T`), `&x`, FFI calls, and `mem_*` operations are outside the
  safe subset. The `unsafe { ... }` block syntax is parsed and preserved in the
  AST so future checks can require it at those operations; today it has no
  semantic effect and is **not** evidence of memory safety.
- Use after `mem_free`, stale integer handles, and pointers into released
  storage remain programmer errors. The runtime registry bounds `mem_read`,
  `mem_set`, and `mem_copy` to live managed blocks; it does not make arbitrary
  dereferences safe.

## Control flow and cleanup

- `defer` calls run in LIFO order on normal scope exit, `return`, `break`, and
  `continue` on the LLVM backend. The builtin native backend rejects `defer`
  with `NX3001`. Process termination and aborts do not run cleanup.
- `?` propagates a compatible error enum value from a concrete `Result`-style
  enum. Generic `Result<T, E>` and cross-enum error conversion are not part of
  the current language.
- `match` over boolean and enum values is exhaustive; a missing variant is a
  semantic error. Guards do not count toward coverage.

## Runtime failure

Runtime failures are reported through the diagnostic channel with source
information when the failing operation is attributable to a source position.
Programs must not rely on failure messages for control flow. APIs that can fail
should expose a checked result; see [error conventions](../std/error-conventions.md).

## Related documents

- [Memory model](../architecture/memory-model.md) — what is and is not checked.
- [Backend support matrix](../backend-support-matrix.md) — per-backend availability.
- [Generic functions](generics.md) — current monomorphization rules.
