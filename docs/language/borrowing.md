# Borrowing and Slice Lifetimes

This document describes the borrow rules that the semantic analyzer enforces
today. It is a precise statement of implemented behavior, not a proposal — see
[defined/undefined behavior](undefined-behavior.md) for what remains
unchecked. The analysis runs identically for the tree interpreter, stack VM,
LLVM backend and (where the construct is in-subset) the builtin native
backend.

## Read-only slices `[]T`

A slice expression `values[start..end]` produces a non-owning `{data, len}`
view:

- The source must be a **named** array or slice binding — slicing a temporary
  is rejected.
- Bounds are checked: negative or reversed constant bounds are
  `NX2001`-class semantic errors; constant bounds beyond a fixed array size are
  rejected; dynamic bounds are checked at runtime.
- A read-only slice does **not** restrict access to its source. The source
  array may be read, written (if `mut`), or sliced again while the view is
  live. The view does not extend the source's lifetime — see
  [memory model](../architecture/memory-model.md).

## Mutable slices `mut []T`

`mut values[start..end]` creates an exclusive mutable borrow. The enforced
rules:

1. **Source must be a named `let mut` array or an existing `mut []T`
slice.** Slicing a temporary, an immutable binding, or a read-only `[]T`
   slice is rejected. `mut view[start..end]` where `view` is itself a
   `mut []T` creates a **reborrow**: the new binding freezes every
   intermediate slice binding on the borrow chain (see below).
2. **One active borrow per array.** Creating `mut s` is rejected while any
   `[]T` or `mut []T` binding already borrows the same root array — including
   read-only slices, which is stricter than a typical borrow checker.
3. **Frozen chain while borrowed.** While a `mut []T` binding `s` is in
   scope, *any* expression that names a binding on its borrow chain is
   rejected — the source array, and for reborrows every intermediate slice
   binding (`mut sub = mut view[a..b]` freezes both `values` and `view`).
   Reads, writes, indexing and re-slicing through them all count as
   accesses. Access resumes only after `s` goes out of scope.
4. **No reassignment.** `mut []T` bindings cannot be reassigned; create a new
   borrow in a new scope instead.
5. **Lexical scope.** Borrows end at the closing brace of the block that
   declares them. There is no path sensitivity inside a scope: once a borrow
   binding exists in a block, it is treated as active for the rest of that
   block regardless of `if`/`else` branches.

Example of the enforced contract:

```npp
fn fill(values: mut[]i64) {
    values[0] = 1
    values[1] += 2
}

fn main() {
    let mut values: [i64; 3] = [0, 0, 0]
    {
        let mut window: mut[]i64 = mut values[0..2]
        window[0] = 9
        // values[0] = 1      // error: 'values' is borrowed by 'window'
    }
    values[2] = 7             // OK: borrow ended with the block
    fill(mut values[0..2])    // OK: new borrow after the previous one ended
}
```

Reborrows chain the same rules through intermediate slices:

```npp
fn main() {
    let mut values: [i64; 6] = [0, 0, 0, 0, 0, 0]
    if true {
        let mut view: mut[]i64 = mut values[0..4]
        if true {
            let mut sub: mut[]i64 = mut view[1..3]   // reborrow of 'view'
            sub[0] = 9
            // view[0] = 1   // error: 'view' is frozen by 'sub'
            // values[0] = 1 // error: 'values' is frozen by 'view' (and 'sub')
        }
        view[1] = 7           // OK: 'sub' ended with the inner block
    }
}
```

## What is NOT checked

The mutable-slice analysis is deliberately narrow. It does **not** provide:

- Borrow tracking through function boundaries beyond `mut []T` parameters.
  The callee receives an exclusive view for the call's duration, and the
  analyzer rejects a single call that passes conflicting shared and mutable
  slices of the same array (`conflicting shared and mutable slices of
  '<array>' passed to one call`), but it does not track borrows that escape
  through return values or persist across calls.
- Two-phase borrows, mutable borrows of **disjoint regions** of the same
  array (`mut a[0..2]` and `mut a[3..5]` simultaneously), or path
  sensitivity: a borrow binding is treated as active for the rest of its
  block regardless of `if`/`else` branches.
- Borrow checking for raw pointers (`Ptr`), `mem_alloc` handles, FFI pointers,
  or pointers stored inside structs/arrays/enums. Those follow the separate
  lexical-region and managed-allocation analyses described in
  [memory model](../architecture/memory-model.md).
- Loop-carried borrow precision: a borrow created inside a loop body is
  analyzed per iteration scope; conflicts that only arise across iterations
  are not diagnosed.
- Any guarantee on the LLVM backend beyond what the semantic analyzer proves;
  the backend trusts the analyzer's verdict.

## Diagnostics

Violations are ordinary semantic errors (source-located, exit code 2), e.g.:

- `cannot access '<array>' while mutable slice '<borrow>' is active`
- `cannot create mutable slice while slice '<borrow>' already borrows '<array>'`
- `mutable slice requires an array declared with 'let mut'`
- `mutable slice bindings cannot be reassigned`
- `cannot mutably borrow a read-only slice` / `reborrowing a mutable slice
  is not supported` (for plain `[]T` slice expressions of `mut []T`
  sources — mutable reborrows go through `mut view[a..b]` only)

## Roadmap

The intended evolution (tracked in
[language-spec](../language-spec.md)) generalizes this subset into region-based
borrowing for `mut []T`, extends exclusivity to disjoint slice regions, and
adds enforced `unsafe { }` blocks for pointer operations the analyzer cannot
prove. Until then, treat every pointer-using program as unsafe — see
[undefined behavior](undefined-behavior.md).
