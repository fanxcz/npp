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
static bool pins[9], stuck, reject;
static unsigned bits, stream, reads, attempts;
bool npp_hal_config(uint64_t pin, bool drain, bool high) {
    (void)drain;
    if (pin < 4 || pin > 8) return false;
    pins[pin] = high;
    return true;
}
void npp_hal_set(uint64_t pin, bool high) {
    assert(pin >= 4 && pin <= 8);
    if (pin == 5 && high) {
        assert(!pins[7]);
        stream = (stream << 1) | pins[6];
        bits++;
    }
    pins[pin] = high;
}
bool npp_hal_sample(uint64_t pin) {
    if (pin == 7) return !stuck;
    assert(pin == 8);
    return ++reads == 1 || reject;
}
bool npp_hal_uart_try(uint64_t byte) {
    assert(byte == 65);
    return ++attempts == 3;
}
int main(void) {
    npp_fw_gpio4_begin();
    assert(npp_fw_elapsed_cycles(0xfffffffeu, 3) == 5);
    npp_fw_pwm4(5, 3, 10);
    assert(edges == 20 && !npp_fw_gpio4_level() && ticks == 98);
    npp_fw_pwm4(2147483648u, 1, 1);
    assert(edges == 20);
    assert(!npp_fw_gpio_output(19, true));
    npp_fw_spi_begin();
    assert(npp_fw_spi_send(165, 1));
    assert(stream == 165 && bits == 8 && pins[7] && !pins[5]);
    assert(!npp_fw_spi_send(1, 0));
    assert(npp_fw_uart0_send(65, 3) && attempts == 3);
    assert(!npp_fw_uart0_send(256, 1));
    assert(!npp_fw_i2c_write(0, 0));
    assert(npp_fw_i2c_write(60, 127) && reads == 3 && pins[8] && pins[7]);
    reads = 0;
    reject = true;
    assert(!npp_fw_i2c_write(60, 0) && reads == 2 && pins[8] && pins[7]);
    stuck = true;
    assert(!npp_fw_i2c_write(60, 0));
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
print('PASS: N++ simulated SPI, I2C, UART, GPIO, PWM, cycle rollover and image framing')
