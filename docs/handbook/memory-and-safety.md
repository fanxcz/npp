# Memory and safety

N++ is statically typed, but it is not a memory-safe language. It offers value semantics for aggregates, checked indexing, a registry for raw memory blocks, and a narrow set of compile-time lifetime checks. It does not offer Rust-style ownership or a general borrow checker. This page states what the implementation actually guarantees, where checks stop, and which failures become diagnostics. The normative statement is in the [memory model](../architecture/memory-model.md); the observable rules are in [semantics](../semantics.md).

## Safety status

| Category | What holds today |
| --- | --- |
| Checked by the type checker | Types, mutability, aggregate initialization, match exhaustiveness, some pointer escapes, some managed-handle use-after-free |
| Checked at runtime | Array and slice bounds, division by zero, live-range checks for `mem_read`/`mem_set`/`mem_copy`, unknown or repeated `mem_free`, instruction budget, arena exhaustion |
| Not guaranteed | Full ownership, general borrow checking, pointer provenance through FFI, thread safety, safety of stale integer handles, deterministic collection of raw allocations |

`unsafe { ... }` is parsed and kept in the AST, but it has no enforcement effect. Writing code inside it neither enables nor disables a check. The strategy is incremental: add move checks, deterministic drop scopes, and real `unsafe` enforcement before calling any part of the language safe. Do not infer safety from explicit type annotations or from the presence of `&`.

The C++ runtime includes a conservative tracing collector for allocations routed through its managed allocator, used by `mem_alloc` and selected string and file helpers. It scans an owning thread's stack and a saved register snapshot, then eligible managed blocks. An integer handle, a pointer stored only on another thread, or an opaque FFI pointer is not guaranteed to keep an allocation alive. Treat the collector as a convenience, not as a language guarantee.

## Value semantics

Structs and arrays are values. Assigning one, passing one to a function, or storing one into an aggregate copies its slots recursively. Both the tree interpreter and the stack VM implement this with a `copy_value` helper; the native backend deep-copies aggregate blocks. Strings are the exception: they are immutable NUL-terminated bytes in the run arena, and a copy shares the same pointer.

```npp
struct Point { x: i64, y: i64 }

fn bump(p: Point) -> Point {
    let mut q = p
    q.x = 99
    return q
}

fn main() {
    let a = Point { x: 1, y: 2 }
    let b = bump(a)
    print(a.x)   // 1: the argument and the local were copies
    print(b.x)   // 99
}
```

`let` is immutable and `let mut` is mutable, but neither changes copy semantics. Initialization of structs and arrays must be complete; partial struct initialization is a semantic error. Assignment to an immutable binding is also rejected.

## Slices are non-owning views

`[]T` is a `{data, len}` view. It does not own the backing storage and does not extend its lifetime. Indexing and length are checked; `string.slice(s, start, end)` uses a half-open range, clamps a negative start to zero, and clamps an end beyond the length to the length. `mut []T` adds an exclusive-borrow rule and is supported only on the LLVM path.

```npp
fn first_half(xs: []i64) -> i64 {
    return xs[0]
}

fn main() {
    let data = [10, 20, 30, 40]
    print(first_half(data[0..2]))
    print(len(data))
}
```

Because a slice is a view, mutating the backing array through an index assignment can be observed through an earlier slice. There is no ownership transfer on slice creation and no automatic invalidation when the original aggregate goes out of scope.

## Raw pointers and `unsafe`

`&x` takes a pointer to the storage for `x`, and `*p` reads or writes through it. The semantic analyzer rejects two known escapes: returning a pointer to function-local storage, and storing a pointer from a nested block into a binding whose scope outlives that block. Pointer provenance is carried conservatively through array, struct and enum initializers and direct field or element updates.

That is the whole static pointer story. The summary over-approximates: a pointer argument mentioned in a returned expression may be treated as an origin even when the runtime path does not return it. Builtin and FFI calls are opaque, so pointers they return have no inferred lifetime. Pointer arithmetic is not part of the checked model.

A pointer to a frame slot is valid only while that frame lives. Returning such a pointer is rejected statically when the pattern is visible; indirect routes through opaque calls are not tracked. `unsafe { ... }` does not change any of these checks.

## The `mem_*` registry

`mem_alloc(bytes)` returns an integer-like handle or zero when no block is produced. `mem_read`, `mem_set`, `mem_copy`, and `mem_free` operate on registered blocks. Every positive-length range operation is validated against a live allocation and must fit entirely inside one block; the registry stays locked for the duration of the check and the operation. Zero-length writes and copies are no-ops. Unknown and repeated frees terminate with a diagnostic.

```npp
fn main() {
    let buffer = mem_alloc(32)
    if buffer == 0 {
        print("Allocation failed")
        return
    }
    mem_set(buffer, 0, 32)
    mem_copy(buffer, buffer, 8)
    mem_free(buffer)
}
```

The analyzer also follows a direct `mem_alloc` result through local aliases and supported user functions. Fixed-point summaries follow a single managed `i64` return origin through identity and forwarding wrappers, recognize functions that return a fresh allocation, propagate direct `mem_free` effects and memory-use effects through helper chains, mark known aliases after release, diagnose double frees, and merge freed state conservatively across branches.

It deliberately stops there. Mixed-origin return paths, aggregate handles, pointer arithmetic, external calls, deferred cleanup, and loop-carried rebindings are not followed. A control-flow join that changes allocation identity drops the static fact. Runtime validation remains authoritative. `defer mem_free(handle)` registers cleanup on lexical exit, including `return`, `break`, and `continue`, but only the LLVM backend executes deferred calls; the builtin native backend rejects them. Process aborts do not run language cleanup.

## Checked arithmetic and runtime failures

Signed integer arithmetic wraps modulo 2^N; `9223372036854775807 + 1` is `-9223372036854775808`. Division or remainder by zero is `NX2001` when the analyzer can prove the constant case, and a runtime failure otherwise. Array, slice, and string indexing are checked the same way: constant out-of-bounds is `NX2001`, dynamic out-of-bounds is a runtime error. Conversion `to_i64(f64)` rounds to nearest with halves away from zero, maps `NaN` to zero, and saturates outside the `i64` range.

| Runtime condition | Code | Exit |
| --- | --- | --- |
| General runtime failure, unknown function | `NX5000` | 2 |
| Division by zero | `NX5001` | 2 |
| Array or slice bounds violation | `NX5002` | 2 |
| Use of a freed block | `NX5003` | 2 |
| Instruction budget exceeded | `NX5004` | 2 |
| Arena exhausted | `NX5005` | 2 |

The process exit code is 2 for both compile-time and runtime failures. Codes are listed in [error codes](../error-codes.md); the runtime range is described in [interpreter design](../interpreter-design.md).

## What is not guaranteed

There is no proof of unique mutable access, no general borrow checker, and no guarantee that arbitrary pointer values stay valid. Runtime objects should be treated as main-thread-owned unless an API documents thread safety. The native arena's 64 MiB exhaustion is a clean error rather than undefined behavior, but that says nothing about stale handles. External pointers passed through FFI remain outside the registry. A deterministic free followed by a raw dereference is still a programming error, even if the analyzer caught the obvious alias form. For host-controlled execution, the budget and arena limit in [embedding](../embedding.md) are the practical safety controls; for compiled programs, the only control is careful use of the documented subset.
