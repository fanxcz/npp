import argparse
import random
import subprocess
import tempfile
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("--npp", required=True)
parser.add_argument("--jit", action="store_true")
parser.add_argument("--cases", type=int, default=100)
args = parser.parse_args()

rng = random.Random(0x4E505046555A)
modes = ["--interp=tree", "--vm"]
if args.jit:
    modes.append("--jit")

with tempfile.TemporaryDirectory(prefix="npp-mode-fuzz-") as tmp:
    root = Path(tmp)
    for case in range(args.cases):
        a = rng.randint(-10000, 10000)
        b = rng.randint(-1000, 1000)
        source = root / f"case{case}.npp"
        source.write_text(
            "fn main() {\n"
            f"    let a = {a}\n"
            f"    let b = {b}\n"
            "    print(a + b)\n"
            "    print(a - b)\n"
            "    print(a * b)\n"
            "}\n",
            encoding="utf-8",
        )
        outputs = []
        for mode in modes:
            result = subprocess.run(
                [args.npp, "run", str(source), mode],
                capture_output=True,
                text=True,
                timeout=10,
            )
            if result.returncode != 0:
                raise SystemExit(f"case {case} {mode} failed: {result.stderr}\n{source.read_text()}")
            outputs.append(result.stdout)
        if any(out != outputs[0] for out in outputs[1:]):
            raise SystemExit(f"case {case} mode mismatch:\n{source.read_text()}\n{outputs}")

print(f"mode fuzz: {args.cases} cases passed")
