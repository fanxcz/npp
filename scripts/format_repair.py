"""Produce a reviewable patch using the actual compiler formatter, never commit it."""
import argparse
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--compiler", required=True, type=Path)
args = parser.parse_args()
compiler = args.compiler.resolve()
files = subprocess.check_output(["git", "ls-files", "-z", "--", "*.npp"]).decode().split("\0")
for name in files:
    if name and not name.startswith("tests/fuzz/corpus/") and "vendor" not in Path(name).parts:
        subprocess.run([str(compiler), "fmt", name], check=True)
with Path("npp-format.patch").open("wb") as stream:
    subprocess.run(["git", "diff", "--binary", "--", "*.npp"], stdout=stream, check=True)
subprocess.run(["git", "restore", "--worktree", "--", "*.npp"], check=True)
print("Formatting patch generated; original failing test remains failed.")
