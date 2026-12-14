"""Verify the staged compiler and SDK through their public build command."""
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from studio_lab import inspect_image


def main(package):
    package = package.resolve()
    compiler = package / 'bin' / ('npp.exe' if os.name == 'nt' else 'npp')
    source = package / 'native/blink.npp'
    subprocess.run([sys.executable, package / 'native/native.py', '--install'], check=True)
    with tempfile.TemporaryDirectory(prefix='npp sdk ') as temp:
        work = Path(temp)
        for folder in ('first build', 'second build'):
            subprocess.run([compiler, 'build-s3', source, work / folder], cwd=work, check=True)
        image = work / 'first build/program.ram.bin'
        data = image.read_bytes()
        if data != (work / 'second build/program.ram.bin').read_bytes():
            raise RuntimeError('RAM images differ between build directories')
        size, entry = inspect_image(data)
        print(f'IRAM={size}, entry={entry:#010x}, SHA-256={hashlib.sha256(data).hexdigest()}', flush=True)
        report = subprocess.check_output(
            [sys.executable, '-m', 'esptool', '--chip', 'esp32s3', 'image-info', image], text=True)
        print(report, end='')
        for field in ('Checksum', 'Validation hash'):
            if not re.search(rf'^{field}:.*\(valid\)$', report, re.MULTILINE):
                raise RuntimeError(f'esptool did not validate the {field.lower()}')


if __name__ == '__main__':
    main(Path(sys.argv[1]))
