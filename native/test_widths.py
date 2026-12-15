"""Compile the same narrow operations for host testing and the S3 emitter."""
from pathlib import Path
import tempfile
import subprocess
import sys

with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    source = root / 'integers.npp'
    source.write_text("""
fn pack(x: u8) -> u8 { return ((x << 1) | 1) ^ 3 }
fn overflow(x: u16) -> bool { return (x + 1) == 0 }
fn mul32(x: u32) -> u32 { return x * x }
fn nonnegative8(x: i8) -> i8 { if x < 0 { return 0 } return x }
fn minus16(x: i16) -> i16 { return x - 2 }
fn signed_right(x: i32) -> i32 { return x >> 2 }
fn wide_add(x: i64) -> i64 { return x + 1 }
fn wide_shift(x: i64) -> i64 { return x >> 2 }
fn wide_negate(x: i64) -> i64 { return -x }
""")
    code = subprocess.check_output([sys.argv[1], 'emit-embedded-c', source], text=True)
    c = root / 'test.c'
    c.write_text(code+"""
#include <assert.h>
int main(void) {
    for (unsigned i=0; i<=255; i++)
        assert(npp_fw_pack(i) == (uint8_t)(((i<<1)|1)^3));
    assert(npp_fw_overflow(65535));
    assert(npp_fw_mul32(0xffffffff) == 1);
    assert(npp_fw_nonnegative8(-128) == 0);
    assert(npp_fw_minus16(-32768) == 32766);
    assert(npp_fw_signed_right(-8) == -2);
    assert(npp_fw_wide_add(INT64_MAX) == INT64_MIN);
    assert(npp_fw_wide_shift(-8) == -2);
    assert(npp_fw_wide_negate(INT64_MIN) == INT64_MIN);
}
""")
    subprocess.run(['cc','-Wall','-Werror','-std=c11',c,'-o',root/'run'], check=True)
    subprocess.run([root/'run'], check=True)
print('PASS: narrow types, masks, promotion and arithmetic shift')
