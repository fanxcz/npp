# Errors and diagnostics

N++ diagnostics carry stable `NX####` codes so scripts, the language server, and CI can match on them without parsing message text. Errors come from different stages: the driver, the frontend, semantic analysis, backend capability checks, and the runtime. This page explains the ranges, how to read a message, how to gather a reproducible report, and the debugging tools that actually exist. The authoritative table is [error codes](../error-codes.md).

## Code ranges

| Range | Stage | Emitted by |
| --- | --- | --- |
| `NX0xxx` | Driver and uncategorized | CLI, project loader, tools without a source position |
| `NX1xxx` | Frontend | Lexer and parser |
| `NX2xxx` | Semantic analysis | Type checker, name resolution, lifetime and borrow rules |
| `NX3xxx` | Backend capability | Feature not supported by the selected backend |
| `NX9xxx` | Lint and quality | `npp lint` and related checks |

Runtime failures use `NX5000` through `NX5005`. That range is documented in [interpreter design](../interpreter-design.md) and produced by the interpreter and VM; it is not part of the stage table in `docs/error-codes.md`.

## Frontend and semantic errors

A lexer failure is `NX1000`: the source could not be tokenized, often because of a stray control character or an unterminated string or comment. A syntax error is `NX1001`, reported with a line and column; parser recovery can emit several independent errors in one run.

```npp
fn main() {
    let x = 1
    print(x
}
```

Semantic analysis aggregates independent failures across declarations and function bodies. `NX2000` is the summary header, `N++ found N semantic errors`, and each following `- ` line is an individual `NX2001`. Typical causes are type mismatches, unknown variables or fields, borrow violations, non-exhaustive `match`, immutable assignment, and invalid literals.

```npp
fn main() {
    let n: i64 = "not a number"
    print(n)
}
```

```bash
npp check broken.npp
npp check broken.npp --backend native
```

`npp check` stops before code generation, so it is the quickest way to separate source errors from backend errors. The language server maps `NX1000`, `NX1001`, and `NX2001` onto editor diagnostics, and uses `NX2001` entries for "unknown variable" quick fixes. Fix the listed failures bottom-up; a later message is often a consequence of an earlier one.

## Backend capability errors

`NX3001` means the program is valid N++ but the selected backend cannot generate it. `NX3000` is a reserved summary header for multi-feature reports. Examples on the builtin native backend include generic function templates, `mut []T`, `defer`, `extern`, and direct `json_*` builtin calls. The emitter's message names the construct and function, commonly as `outside the builtin native v0 subset`.

```bash
npp check app.npp --backend native   # reports NX3001 without invoking Clang or LLVM
npp explain-backend app.npp          # shows how auto selection decides
npp build app.npp --backend native   # same code, with the emitter's precise reason
```

With `--backend auto`, the limitation appears only when the LLVM fallback cannot proceed either; forcing `native` surfaces it directly. The full feature-by-feature picture is in the [backend support matrix](../backend-support-matrix.md). A JIT build problem is not an `NX` code at all: `npp run file.npp --jit` on a compiler built without the adapter fails with a plain `[backend-unsupported]` message from the driver.

## Runtime errors

The interpreter and VM emit runtime failures in the same format as compiler diagnostics: code, file, line, column, and message. The process exits with status 2.

| Code | Meaning |
| --- | --- |
| `NX5000` | General runtime failure, including an unknown function |
| `NX5001` | Division by zero |
| `NX5002` | Array or slice index out of bounds |
| `NX5003` | Use of a freed block |
| `NX5004` | Instruction budget exceeded |
| `NX5005` | Arena exhausted |

The same conditions that are provable at compile time produce `NX2001` instead. A literal `1 / 0` or a fixed out-of-range index fails during semantic analysis; the same operation computed from input fails at runtime. The native backend has its own abort messages, such as `index out of bounds`, while its 64 MiB string arena ends with a clean exhaustion error.

## Reading a diagnostic

Read the code first, then the source position, then the message. The code tells you which stage failed and is safe to grep for in logs. The position points at the expression or declaration that triggered the failure, not always at the earliest cause. The message usually names the symbol and the expected type. Because semantic analysis collects many independent failures, a long report can still be a single root mistake repeated in several bodies.

Warnings use the same numbering scheme. `NX9001` reports trailing spaces or tabs at the end of a line, and `NX9002` reports `TODO` or `FIXME` markers; CRLF line endings are ignored for `NX9001`. Driver-level problems without a source position use `NX0000`, for example a missing file or a project manifest problem. The golden runners in [testing](../development/testing.md) deliberately match diagnostic codes rather than prose, which is why message wording may change while codes stay stable.

## Reproducible reports

Include the exact command, the full source, the selected backend, the compiler version, and the toolchain state. Reduce the program only after the failure reproduces unchanged.

```bash
npp --version
npp doctor --json
npp check app.npp --backend native
npp build app.npp -o app --backend llvm --emit-ir
ctest --test-dir build -R 'npp_(diagnostics_smoke|negative_tests)' --output-on-failure
```

If the failure involves a test, name the CTest test and the build configuration. If it involves generated code, state whether LLVM or the builtin backend was used. For repository changes, `python scripts/audit_repository.py` is the preflight that checks tracked files before packaging.

## Debugger workflow

N++ has no source-level debugger protocol, source maps, or variable mapping back to `.npp` names. There is no debug adapter for an editor. The supported workflows are narrower:

- Add `print` calls around the failing expression. Concatenation converts `i64`, `f64`, and `bool` values to strings; there is no general format-string interpolation.
- Emit LLVM IR with `npp build app.npp -o app --emit-ir` and inspect the result. The builtin native backend emits machine code directly and produces no IR.
- Use GDB or LLDB on a compiled executable for machine-level inspection.
- Reproduce compiler and frontend crashes with the sanitizer build recipe in [debugging](../development/debugging.md). Those flags instrument the C++ tools, not a separately generated N++ executable.

```npp
fn calculate(value: i64) -> i64 {
    print("input = " + value)
    let result = value * 2
    print("result = " + result)
    return result
}

fn main() {
    print(calculate(21))
}
```

Do not expect a breakpoint in a `.npp` file to work. If print-based tracing changes the behavior, suspect a timing or initialization issue rather than a debugger problem.

## Common fixes

| Symptom | Likely code | Fix |
| --- | --- | --- |
| Unexpected token at a reported column | `NX1001` | Check delimiters and the lines before the caret |
| Red or repeated messages about one symbol | `NX2000` / `NX2001` | Fix the first listed failure, then recheck |
| Works with `llvm`, fails with `native` | `NX3001` | Use `npp check --backend native` to identify the construct, or select LLVM |
| Program exits 2 only with certain input | `NX5001` / `NX5002` | Guard divisors and indices; check dynamic bounds |
| Run ends after many iterations | `NX5004` / `NX5005` | Raise the host budget or arena limit, or reduce allocations |
| Trailing whitespace warning in CI | `NX9001` | Run `npp fmt` or remove the trailing characters |

Consult the [semantics](../semantics.md) contract when two modes disagree about the same program: the expected result is identical stdout, exit code, and diagnostic code across modes.
