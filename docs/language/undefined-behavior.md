# Defined Behavior and Undefined Behavior

This document is the normative contract for what an N++ program may rely on.
It complements [semantics](../semantics.md) (Russian working contract) and
[memory model](../architecture/memory-model.md). Where the documents overlap,
the stricter guarantee wins; where they disagree, this file lists the gap as
**unspecified** rather than guessing.

N++ 3.x is **not memory-safe**. Nothing on this page grants Rust-style
ownership or borrowing guarantees. The categories below are:

- **Guaranteed** — every conforming backend and execution mode must produce
  this result.
- **Checked** — violations are rejected by a diagnostic (`NX####`) or a
  runtime error with exit code 2; they are not UB.
- **Unspecified** — behavior is currently deterministic on some paths but not
  part of the language contract; programs must not depend on it.
- **Undefined** — the compiler/runtime gives no guarantee; the program may
  crash, corrupt memory, or behave differently per backend.

## Guaranteed behavior

These hold for every backend (`native`, `llvm`, `auto`) and every execution
mode (compiled binary, tree interpreter, stack VM) unless a row says
otherwise.

| Area | Guarantee |
|---|---|
| Types, mutability, exhaustiveness | Checked before code generation (`NX2000`/`NX2001`). `let` bindings are immutable; `match` over finite domains must be exhaustive. |
| Integer arithmetic | Two's complement, wraparound modulo 2^N for every fixed-width type. `i64` overflow wraps; it is not UB and not a trap. |
| Floating point | IEEE-754 binary32/binary64, round-to-nearest-even. fast-math is never enabled. `NaN`, `inf`, `-inf` are representable and print as `nan`/`inf`/`-inf`. |
| `to_i64(f64)` | Rounds to nearest, ties away from zero; `NaN` → `0`; out-of-range saturates. |
| String representation | `string` is UTF-8 bytes terminated by NUL. `len`/`byte_at` count bytes; `chars`/`char_at` count code points. |
| Slice bounds | `[]T` indexing is bounds-checked. Constant out-of-range is `NX2001`; dynamic violation is a runtime error (exit 2). |
| Array/slice indexing | Same bounds contract as slices. |
| Evaluation order | Function arguments and operands evaluate left-to-right. `&&`/`||` short-circuit. |
| `defer` | LLVM backend: LIFO on normal exit, `return`, `break`, `continue`. Native backend: rejected as unsupported (`NX3001`). Process abort does not run deferred calls. |
| Diagnostics | Stable `NX####` codes with file/line/column; runtime errors use exit code 2. |
| Compile-time determinism | Same source + same backend ⇒ same diagnostics. |

## Checked errors (not UB)

| Violation | Where caught |
|---|---|
| Division/remainder by zero (constant) | Semantic analysis, `NX2001` |
| Division/remainder by zero (dynamic) | Runtime error, exit 2 |
| Out-of-bounds array/slice index | `NX2001` if constant, runtime error otherwise |
| `mem_read`/`mem_set`/`mem_copy` on unknown or out-of-range block | Runtime registry check |
| Double `mem_free`, free of unknown handle | Semantic check or runtime registry error |
| Returning pointer to function-local storage | Semantic analysis (lexical-region check) |
| Non-exhaustive `match` | `NX2001` |
| Use of undeclared name / type mismatch | `NX2000`/`NX2001` |

## Unspecified behavior

Programs must not rely on these; they are deterministic today only by
implementation accident.

- **Pointer provenance beyond the documented checks.** The analyzer tracks
  direct borrows, simple aliases and conservative aggregate propagation. Mixed
  return paths, pointer arithmetic, opaque FFI/builtin returns, and
  loop-carried rebindings are *not* followed — see
  [memory model](../architecture/memory-model.md). A pointer that passes the
  checks is still not proven valid at every use site.
- **`mem_alloc` handle lifetime.** The registry bounds managed-memory helpers,
  but dereferencing a stale `i64` handle through `mem_read` is only as safe as
  the registry entry; raw pointer dereference of freed storage is undefined
  (below).
- **Floating-point environment.** The host rounding mode, FTZ/DAZ flags and
  extended-precision x87 behavior are inherited from the platform. Do not rely
  on denormal flushing or on results differing in the last ULP across hosts.
- **Threading.** Runtime objects are main-thread-owned unless an API documents
  otherwise. Concurrent access to shared runtime state is a data race with no
  defined outcome. The managed allocator's collector is per-thread and
  conservative; pointers held only by another thread do not keep allocations
  alive.
- **GC timing.** The C++ runtime's conservative collector may or may not
  reclaim a given allocation at a given point. Finalization order and prompt
  reclamation are not guaranteed; call `mem_free` for deterministic release.
- **String interning / identity.** Two equal strings may or may not share
  storage. Never compare strings by address.
- **Hash/map iteration order** for unordered collections, unless a module
  documents a deterministic order.
- **`unsafe { ... }`** is parsed and preserved in the AST but currently has no
  enforcement effect — it neither enables nor disables checks.

## Undefined behavior

The following have **no** correctness guarantee on any backend. The compiler
may diagnose some of them statically; if it does not, the result is undefined.

- **Dereferencing an invalid pointer.** `*p` where `p` does not point to a live,
  correctly-typed object — including pointers derived from freed `mem_alloc`
  blocks, out-of-bounds arithmetic on `Ptr`, pointers fabricated from
  integers, and pointers returned from opaque FFI calls that the callee does
  not guarantee.
- **Writing through a pointer to immutable storage** (`let` bindings, string
  bytes, read-only slice backing) when the write is not statically rejected.
- **Use-after-free through raw pointers.** `mem_free` invalidates the managed
  handle; any pointer previously derived from that block must not be
  dereferenced. The runtime cannot detect all such uses.
- **Out-of-bounds access through raw pointers.** Pointer arithmetic is not
  bounds-checked; only `[]T`/array indexing carries the checked contract.
- **Violating `mut []T` exclusivity** on the LLVM backend outside the
  documented lexical subset — e.g., mutating through an aliased slice while a
  conflicting borrow is live.
- **Data races** on any shared mutable state (see Unspecified → may manifest
  as corruption).
- **Stack exhaustion** via unbounded recursion where the runtime does not
  install a guard — a crash is acceptable; silent wrong results are not
  promised either way.

## Backend-specific notes

- **Builtin native (`--backend native`)**: covers a documented subset
  (`docs/backend-support-matrix.md`). Constructs outside the subset are
  rejected with `NX3001`, never silently miscompiled. Its arena is capped at
  64 MiB; exhaustion is a runtime error, not UB.
- **LLVM path**: the full language surface. FFI (`extern`) declarations place
  the burden of ABI correctness and pointer validity on the caller; pointers
  crossing the FFI boundary are outside the managed registry.
- **Interpreter / VM**: share the semantic contract; a program that is UB in
  compiled code is equally undefined there — do not treat interpreter
  "success" as proof of safety.

## Roadmap

The intended direction (tracked in
[language-spec](../language-spec.md)) is incremental ownership: move
semantics, deterministic drop scopes, enforced `unsafe` blocks, and finally a
real borrow checker. Until those land, every pointer-using program should be
treated as `unsafe` by default.
