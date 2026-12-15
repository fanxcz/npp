"""Check the embedded C subset against the N++ VM and a host C harness."""

import argparse
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("npp", type=Path)
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
    args = parser.parse_args()
    npp = str(args.npp.resolve())
    source = """
fn calculate(limit: u64) -> u64 {
    let mut i: u64 = 0
    let mut sum: u64 = 0
    while i < limit {
        i = i + 1
        if i == 2 { continue }
        sum = sum + i
        if i == 4 { break }
    }
    let top: u64 = 18446744073709551615
    return (top + 1) + sum
}
"""
    with tempfile.TemporaryDirectory() as work:
        path = Path(work)
        npp_source = path / "test.npp"
        npp_source.write_text(source)
        c = subprocess.check_output([npp, "emit-embedded-c", str(npp_source)], text=True)
        executable = path / "test"
        (path / "test.c").write_text(c + """
#include <stdio.h>
#include <inttypes.h>
int main(void) {
    printf("%" PRIu64 "\\n", npp_fw_calculate(10));
    return 0;
}
""")
        subprocess.run(
            [args.cc, "-std=c11", "-Wall", "-Wextra", "-Werror",
             str(path / "test.c"), "-o", str(executable)], check=True)
        output = subprocess.check_output([str(executable)], text=True).strip()
        npp_source.write_text(source + """
fn main() {
    let limit: u64 = 10
    print(calculate(limit))
}
""")
        vm = subprocess.check_output([npp, "run", str(npp_source), "--vm"], text=True).strip()
        assert output == vm == "8", (output, vm)
        npp_source.write_text("fn bad() -> f64 { return 1.5 }\n")
        result = subprocess.run([npp, "emit-embedded-c", str(npp_source)], capture_output=True, text=True)
        assert result.returncode and not result.stdout and "only u64" in result.stderr, result
        print("PASS: generated C and VM agree on wraparound and control flow; floating-point types rejected")


if __name__ == "__main__":
    main()
