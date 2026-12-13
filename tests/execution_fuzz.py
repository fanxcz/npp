"""Differential execution fuzzer for N++.

Generates deterministic programs from a safe subset shared by the tree
interpreter, stack VM, JIT, builtin native backend and LLVM backend, then
compares exit status and stdout across execution modes. Compiled backends are
exercised on a smaller prefix of cases because each build invokes clang++.

Usage:
    python tests/execution_fuzz.py --npp build/npp [--jit] [--cases 60]
        [--compiled-cases 8] [--seed 0x4E505046555A]
"""

import argparse
import random
import subprocess
import sys
import tempfile
from pathlib import Path

INT_OPS = ["+", "-", "*", "&", "|", "^"]
CMP_OPS = ["<", "<=", ">", ">=", "==", "!="]


def gen_expr(rng, vars_, depth):
    """Return an i64 expression string. vars_ is a list of live variable names."""
    if depth <= 0 or not vars_ or rng.random() < 0.3:
        if vars_ and rng.random() < 0.6:
            return rng.choice(vars_)
        return str(rng.randint(-1000, 1000))
    kind = rng.random()
    if kind < 0.55:
        op = rng.choice(INT_OPS)
        return f"({gen_expr(rng, vars_, depth - 1)} {op} {gen_expr(rng, vars_, depth - 1)})"
    if kind < 0.75:
        # Division/remainder only by nonzero literals: keeps programs total.
        # N++ uses `/` for division (`//` starts a comment) and `%` for remainder.
        d = rng.randint(1, 97)
        op = rng.choice(["/", "%"])
        return f"({gen_expr(rng, vars_, depth - 1)} {op} {d})"
    if kind < 0.9:
        return f"({gen_expr(rng, vars_, depth - 1)} << {rng.randint(0, 8)})"
    return f"({gen_expr(rng, vars_, depth - 1)} >> {rng.randint(0, 8)})"


def _scoped(rng, vars_, indent, out, count, frozen):
    """Generate `count` statements in a nested block scope, then drop the
    bindings they declared so they cannot leak into the enclosing scope."""
    mark = len(vars_)
    inner = []
    for _ in range(count):
        gen_stmt(rng, vars_, indent, inner, frozen)
    del vars_[mark:]
    out.extend(inner)


def gen_stmt(rng, vars_, indent, out, frozen):
    pad = "    " * indent
    roll = rng.random()
    # While-loop counters are frozen: assigning to them from nested statements
    # could reset the counter and turn a bounded loop into an infinite one.
    assignable = [v for v in vars_ if v not in frozen]
    if roll < 0.45 or not vars_ or (roll < 0.6 and not assignable):
        expr = gen_expr(rng, vars_, 2)
        name = f"v{len(vars_)}"
        vars_.append(name)
        out.append(f"{pad}let mut {name}: i64 = {expr}")
    elif roll < 0.6:
        name = rng.choice(assignable)
        out.append(f"{pad}{name} = {gen_expr(rng, vars_, 2)}")
    elif roll < 0.75:
        # Bounded for loop; body may declare/print.
        a, b = sorted((rng.randint(0, 5), rng.randint(0, 5)))
        out.append(f"{pad}for i{indent} in {a}..{b + 1} {{")
        _scoped(rng, vars_, indent + 1, out, rng.randint(1, 3), frozen)
        out.append(f"{pad}}}")
    elif roll < 0.85:
        # Bounded while loop: counter guarantees termination. The counter
        # itself is declared in the enclosing scope.
        name = f"w{indent}_{len(vars_)}"
        vars_.append(name)
        limit = rng.randint(1, 6)
        out.append(f"{pad}let mut {name}: i64 = 0")
        out.append(f"{pad}while {name} < {limit} {{")
        out.append(f"{pad}    {name} = {name} + 1")
        _scoped(rng, vars_, indent + 2, out, rng.randint(0, 2),
                frozen | {name})
        out.append(f"{pad}}}")
    elif roll < 0.93:
        # if/else on a comparison
        name = rng.choice(vars_)
        op = rng.choice(CMP_OPS)
        k = rng.randint(-50, 50)
        out.append(f"{pad}if {name} {op} {k} {{")
        _scoped(rng, vars_, indent + 1, out, rng.randint(1, 2), frozen)
        out.append(f"{pad}}} else {{")
        _scoped(rng, vars_, indent + 1, out, rng.randint(0, 2), frozen)
        out.append(f"{pad}}}")
    else:
        # print a deterministic expression
        if rng.random() < 0.7:
            out.append(f"{pad}print({gen_expr(rng, vars_, 2)})")
        else:
            name = rng.choice(vars_)
            out.append(f"{pad}print({name} {rng.choice(CMP_OPS)} {rng.randint(-20, 20)})")


def gen_program(rng):
    vars_ = []
    body = []
    for _ in range(rng.randint(6, 14)):
        gen_stmt(rng, vars_, 1, body, frozenset())
    # Deterministic summary print so every program emits output.
    if vars_:
        body.append(f"    print({vars_[-1]})")
    return "fn main() {\n" + "\n".join(body) + "\n}\n"


def run_mode(npp, source, mode_args, cwd):
    return subprocess.run(
        [npp, "run", str(source), *mode_args],
        capture_output=True,
        text=True,
        timeout=30,
        cwd=cwd,
    )


def normalize(text):
    return text.replace("\r\n", "\n").rstrip("\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--npp", required=True)
    ap.add_argument("--jit", action="store_true")
    ap.add_argument("--cases", type=int, default=60)
    ap.add_argument("--compiled-cases", type=int, default=8)
    ap.add_argument("--seed", type=lambda s: int(s, 0), default=0x4E505046555A)
    args = ap.parse_args()

    rng = random.Random(args.seed)
    modes = [["--interp=tree"], ["--vm"]]
    if args.jit:
        modes.append(["--jit"])

    with tempfile.TemporaryDirectory(prefix="npp-exec-fuzz-") as tmp:
        root = Path(tmp)
        compiled_checked = 0
        for case in range(args.cases):
            source = root / f"case{case}.npp"
            source.write_text(gen_program(rng), encoding="utf-8")

            outputs = []
            codes = []
            for mode in modes:
                result = run_mode(args.npp, source, mode, tmp)
                if result.returncode != 0:
                    raise SystemExit(
                        f"case {case} {' '.join(mode)} failed rc={result.returncode}:\n"
                        f"{result.stderr}\n{source.read_text()}")
                outputs.append(normalize(result.stdout))
                codes.append(result.returncode)

            if case < args.compiled_cases:
                for backend in ("auto", "llvm"):
                    exe = root / f"case{case}-{backend}.exe"
                    build = subprocess.run(
                        [args.npp, "build", str(source), "-o", str(exe),
                         "--backend", backend],
                        capture_output=True, text=True, timeout=300, cwd=tmp)
                    if build.returncode != 0:
                        raise SystemExit(
                            f"case {case} build --backend {backend} failed:\n"
                            f"{build.stdout}\n{build.stderr}\n{source.read_text()}")
                    run = subprocess.run([str(exe)], capture_output=True, text=True,
                                         timeout=30, cwd=tmp)
                    if run.returncode != 0:
                        raise SystemExit(
                            f"case {case} {backend} binary exited {run.returncode}:\n"
                            f"{run.stderr}\n{source.read_text()}")
                    outputs.append(normalize(run.stdout))
                    codes.append(run.returncode)
                compiled_checked += 1

            if any(out != outputs[0] for out in outputs[1:]):
                raise SystemExit(
                    f"case {case} output mismatch:\n{source.read_text()}\n"
                    + "\n---\n".join(outputs))
            if any(code != codes[0] for code in codes[1:]):
                raise SystemExit(f"case {case} exit-code mismatch: {codes}")

        print(f"execution fuzz: {args.cases} cases passed "
              f"({compiled_checked} also compiled with auto+llvm backends)")


if __name__ == "__main__":
    sys.exit(main())
