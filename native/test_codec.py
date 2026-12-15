"""Exercise the actual generated C codec, not a second implementation."""
from pathlib import Path
import subprocess
import sys
import tempfile

source = Path(__file__).resolve().parent / "modules/codec.npp"
with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    code = subprocess.check_output([sys.argv[1], "emit-embedded-c", str(source)], text=True)
    harness = work / "test.c"
    harness.write_text(code + r"""
#include <assert.h>
int main(void) {
    uint64_t crc = 65535;
    for (const char *p = "123456789"; *p; ++p) crc = npp_fw_crc16_update(crc, (unsigned char)*p);
    assert(crc == 0x29b1);
    for (int i = -127; i <= 127; ++i) assert(npp_fw_axis_encode(i) == i + 127);
    assert(npp_fw_axis_encode(INT64_MIN) == 255);
    assert(npp_fw_axis_encode(INT64_MAX) == 255);
    assert(npp_fw_elapsed32(5, UINT32_MAX - 4) == 10);
    assert(npp_fw_deadline_due32(5, UINT32_MAX - 4, 10));
    assert(!npp_fw_deadline_due32(5, UINT32_MAX - 4, 11));
    assert(npp_fw_span_fits(4096, 0, 4096));
    assert(!npp_fw_span_fits(4097, 0, 4096));
    assert(!npp_fw_span_fits(UINT64_MAX - 1, 8, UINT64_MAX));
    assert(npp_fw_span_fits(UINT64_MAX - 1, 1, UINT64_MAX));
}
""", encoding="utf-8")
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", str(harness), "-o", str(work/"test")], check=True)
    subprocess.run([str(work/"test")], check=True)
print("PASS: generated N++ codec")
