"""Time the same call-heavy VM program with two release builds."""
import argparse
from pathlib import Path
from statistics import median
import subprocess
from time import perf_counter_ns

ROOT = Path(__file__).resolve().parents[1]


def measure(executable):
    start = perf_counter_ns()
    run = subprocess.run([executable, "run", "tests/vm_calls_bench.npp", "--vm"],
                         cwd=ROOT, capture_output=True, check=True, text=True)
    elapsed = (perf_counter_ns() - start) / 1e6
    if run.stdout.splitlines() != ["121393", "true", "false", "21"]:
        raise ValueError(f"{executable} returned unexpected results")
    return elapsed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--pairs", type=int, default=15)
    args = parser.parse_args()
    if args.pairs < 1:
        parser.error("at least one pair is required")
    programs = [args.baseline.resolve(), args.candidate.resolve()]
    samples = [[], []]
    for program in programs:
        measure(program)
    for i in range(args.pairs):
        for j in (i % 2, 1 - i % 2):
            samples[j].append(measure(programs[j]))
    before, after = map(median, samples)
    print(f"{args.pairs} pairs, median wall time including startup")
    print(f"{before:.2f} ms -> {after:.2f} ms ({(after / before - 1) * 100:+.1f}%)")


if __name__ == "__main__":
    main()
