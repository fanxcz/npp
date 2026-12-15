"""Compile generated C for embedded records, fixed buffers and typed pointers."""
from pathlib import Path
import subprocess
import sys
import tempfile

SOURCE = """
struct Report {
    x: i64
    y: i64
}

fn store(out: *i64, value: i64) {
    *out = value
}

fn report_sum() -> i64 {
    let a = Report { x: 4, y: 7 }
    let mut b = a
    b.x = b.x + 5
    return a.x + b.x + b.y
}

fn buffer_sum(index: i64) -> i64 {
    let mut data = [1, 2, 3]
    let copy = data
    data[index] = 9
    return data[index] + copy[index]
}

fn pointer_value() -> i64 {
    let mut value: i64 = 10
    let p = &value
    store(p, 42)
    return *p + 1
}
"""

with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    source = root / "test.npp"
    source.write_text(SOURCE, encoding="utf-8")
    code = subprocess.check_output([sys.argv[1], "emit-embedded-c", str(source)], text=True)
    harness = root / "test.c"
    harness.write_text(code + """
#include <assert.h>
int main(int argc, char **argv) {
    (void)argv;
    if (argc > 1) return (int)npp_fw_buffer_sum(-1);
    assert(npp_fw_report_sum() == 20);
    assert(npp_fw_buffer_sum(0) == 10);
    assert(npp_fw_buffer_sum(2) == 12);
    assert(npp_fw_pointer_value() == 43);
    return 0;
}
""", encoding="utf-8")
    binary = root / "test"
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                    str(harness), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
    assert subprocess.run([str(binary), "oob"]).returncode != 0
print("PASS: generated C records, buffers, typed pointer stores and bounds trap")
