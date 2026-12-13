# Performance

Performance work in N++ starts with distinguishing the program from the launcher. `npp bench` measures whole-process runs, so short programs are mostly operating-system overhead, while the difference between execution modes is a separate question. This page explains what the benchmark command measures, where time goes in each mode, and which language patterns create avoidable work. The published local numbers are in [benchmarks](../benchmarks.md); the command syntax is in [bench](../tooling/bench.md).

## Measuring with `npp bench`

```bash
npp bench
npp bench src/main.npp
npp bench src/main.npp --runs 10
```

The command compiles the source once to a temporary executable, runs it repeatedly, and prints average, minimum, median, and maximum elapsed time in microseconds. The default is five runs. A nonzero exit code from any run fails the benchmark. It measures the project entry point when no file is given and therefore needs `npp.toml`.

There is no warmup count, named benchmark function, JSON or CSV output, baseline comparison, confidence interval, throughput metric, or embeddable benchmark API. Flags such as `--warmup` and `--format` from older descriptions are not implemented. Because process startup is included, a program that finishes in a few milliseconds tells you very little about its inner loop. Use enough runs, repeat the measurement, and compare only results gathered on the same machine with the same binary.

## Where the time goes

| Mode | Main cost | What the published numbers say |
| --- | --- | --- |
| Compiled native / LLVM | Machine code runs directly; startup is process launch plus runtime initialization | Not included in the local comparison; both compile rather than interpret |
| Stack VM | Bytecode dispatch, slot loads and stores, recursive value copying, limited builtins | 57 ms for 200,000 loop iterations in `tests/vm_bench.npp` |
| Tree walker | AST node dispatch with dynamic casts, name lookup through frames, more allocations | 193 ms for the same program, about 3.4 times slower |
| JIT | VM execution with a compiled two-argument `i64` add helper | No comparison sample yet |

Those figures came from one Windows x64 machine with Clang 23.1.3 and include process launch, which understates the VM's advantage. They are a single data point, not a contract. Run `npp run tests/vm_bench.npp --interp=tree` and `npp run tests/vm_bench.npp --vm` yourself before drawing conclusions. The [JIT guide](jit-guide.md) explains why there is no JIT result: only one tiny function shape is compiled.

Compiled modes avoid per-statement dispatch entirely. The native backend emits machine code without an external compiler and targets a documented subset; LLVM covers the full language through a C++ toolchain. When a workload is dominated by interpreted loops, moving it to a built executable is the largest available change.

## Value representation and copying

Both walkers use a tagged `Value`: integer, unsigned, float, boolean, string, enum, struct, array, slice, pointer, function, and a void-like result. A struct or array assignment copies its slots recursively; a copy of a struct containing arrays copies those arrays too. Strings are different. They are immutable NUL-terminated bytes in the run arena, and a `Value::String` is a pointer to them, so assignment shares the bytes rather than duplicating them.

```npp
struct Point { x: i64, y: i64 }

fn move_point(p: Point) -> i64 {
    return p.x + p.y
}

fn main() {
    let a = Point { x: 1, y: 2 }
    print(move_point(a))
    print(a.x)
}
```

The parameter `p` is a copy, so mutating it would not change `a`. That is required by [semantics](../semantics.md), but it means passing a large aggregate repeatedly pays for a deep copy in both the tree walker and the VM. Prefer a read-only slice when a function only needs to inspect elements:

```npp
fn sum(xs: []i64) -> i64 {
    let mut total = 0
    for x in xs {
        total += x
    }
    return total
}

fn main() {
    let data = [1, 2, 3, 4]
    print(sum(data[1..4]))
}
```

A slice is a non-owning `{data, len}` view, so passing one does not copy the backing array. It does not extend the array's lifetime.

## Allocation tips

The interpreter and VM use one arena per script run with a bump allocator and no per-object reclamation; the whole arena is released when the run ends. An embedded host supplies the arena and its limit, and exceeding that limit produces `NX5005`. The native backend reserves a 64 MiB string arena at startup and reports exhaustion as a clean error. The C++ runtime also has a conservative collector for allocations routed through its managed allocator, including `mem_alloc` and some string and file helpers, but that is runtime behavior and not a language-level safety guarantee. See the [memory model](../architecture/memory-model.md) for the precise limits.

Practical consequences:

- Avoid repeated `s = s + piece` in a long loop. Each step builds a new string in the arena.
- Allocate a raw buffer once with `mem_alloc` and reuse it, then release it explicitly; use `defer mem_free` where the LLVM backend is available.
- Keep allocation out of hot helper calls. A function returning a fresh aggregate allocates and copies on every call.
- Prefer a preallocated array and index assignment when you need to fill storage:

```npp
fn fill() -> i64 {
    let mut buffer = [0, 0, 0, 0]
    for i in 0..4 {
        buffer[i] = i
    }
    return buffer[3]
}

fn main() {
    print(fill())
}
```

- `string.len` counts bytes while `string.chars` walks code points. Calling either inside a tight loop adds work; hoist the result if the string does not change.

## Fixed-width types

`i8`, `i16`, `i32`, the unsigned variants, and `f32` are part of the documented native subset. The builtin emitter stores them in canonical sign- or zero-extended slots, uses wrap-around arithmetic, and performs unsigned division and comparison where the source type requires it. `f32` uses scalar-single SSE operations and is printed through `f64` formatting, matching the native path's documented behavior.

Use these types for the layout and overflow semantics they express, not as a speed switch. In the tree walker and VM a small integer still lives in a 64-bit `Value` slot, so narrowing a variable rarely changes execution time. In compiled code the benefit depends on the operation and target, and no published benchmark isolates it. Fixed-width arithmetic wraps modulo 2^N rather than trapping, which is a semantic choice described in [semantics](../semantics.md).

## Avoiding quadratic patterns

The common accidental quadratic shapes are string concatenation in a loop, repeated deep copying of a growing array through call arguments or assignment, and rebuilding a slice or aggregate to read one more element. Replace each with storage allocated once and modified in place, or with a non-owning view. If a function needs to scan a large array, pass `[]T` rather than `[T; n]`. If a loop needs to accumulate text, collect pieces first or move that work into a compiled program. Confirm any change against the golden cases so that a faster path still produces identical output.

## Measurement workflow

1. Verify the toolchain with `npp doctor --json` and record the `npp --version` output.
2. Run `npp check` and a relevant focused CTest before timing; correctness comes first.
3. Compile once, run with several `--runs` values, and note the median rather than one lucky sample.
4. Repeat on the same idle machine, comparing tree, VM, and a built executable with identical source.
5. Keep the backend in the record. `npp bench` uses the normal auto selection, so a source that fits the native subset is not measuring LLVM; compare separately built executables with an external timer if you need that distinction.
6. Treat a result as a local observation. There is no cross-platform benchmark suite, and graphics, audio, and input are not covered.

Realistic expectations: a simple loop is roughly three times faster in the VM than in the tree walker on the one measured setup, compiled modes should be faster still for steady-state work, and the JIT has no supporting sample. Do not extrapolate those ratios to a different program or host.
