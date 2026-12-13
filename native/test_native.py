import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
from native import BASE, ROOT, emit, ram_image

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    emit(sys.argv[1], ROOT / 'blink.npp', work)
    harness = work / 'test.c'
    harness.write_text("""
#include <assert.h>
#include "unit.c"
static uint32_t ticks = 0xfffffffeu;
static unsigned edges;
static bool level;
void npp_hal_gpio4_output(void) { level = false; }
void npp_hal_gpio4_write(bool high) { assert(high != level); level = high; ++edges; }
bool npp_hal_gpio4_read(void) { return level; }
uint64_t npp_hal_cycles(void) { return ticks++; }
int main(void) {
    npp_fw_gpio4_begin();
    assert(npp_fw_elapsed_cycles(0xfffffffeu, 3) == 5);
    npp_fw_pwm4(5, 3, 10);
    assert(edges == 20 && !npp_fw_gpio4_level() && ticks == 98);
    npp_fw_pwm4(2147483648u, 1, 1);
    assert(edges == 20);
}
""")
    subprocess.run(['cc', '-std=c11', '-Wall', '-Werror', harness, '-o', work/'test'], check=True)
    subprocess.run([work/'test'], timeout=3, check=True)

for size in (4, 12, 16, 65536):
    data = ram_image(b'\x01' + bytes(size-1), BASE)
    assert data[:4] == b'\xe9\x01\x02\x20' and data[12] == 9
    assert struct.unpack_from('<II', data, 24) == (BASE, size)
    assert len(data) % 16 == 0 and data[-33] == 0xee
    assert hashlib.sha256(data[:-32]).digest() == data[-32:]
for size, entry in [(0, BASE), (65540, BASE), (3, BASE), (4, BASE+4), (8, BASE+1)]:
    try:
        ram_image(bytes(size), entry)
    except ValueError:
        continue
    raise AssertionError('unsafe segment accepted')
print('PASS: N++ simulated GPIO, PWM, cycle rollover and image framing')
