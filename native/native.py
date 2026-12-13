"""N++ ESP32-S3 RAM build driver. No serial or flash operations."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import struct
import subprocess
import tarfile
import tempfile
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parent
TOOLS = Path.home() / '.npp' / 'xtensa-14.2.0_20251107'
BASE = 0x40380000


def install():
    machine = platform.machine().lower()
    arm = machine in ('arm64', 'aarch64')
    if machine not in ('arm64', 'aarch64', 'amd64', 'x86_64'):
        raise ValueError('Unsupported host architecture')
    key = {'Darwin': 'macos-arm64' if arm else 'macos',
           'Linux': 'linux-arm64' if arm else 'linux-amd64',
           'Windows': 'win64'}[platform.system()]
    spec = json.loads((ROOT / 'toolchains.json').read_text())[key]
    TOOLS.parent.mkdir(parents=True, exist_ok=True)
    if TOOLS.exists():
        print('Already installed:', TOOLS)
        return
    with tempfile.TemporaryDirectory(dir=TOOLS.parent) as tmp:
        path = Path(tmp) / 'archive'
        print('Downloading', spec['url'], flush=True)
        with urllib.request.urlopen(spec['url'], timeout=90) as response, path.open('wb') as out:
            shutil.copyfileobj(response, out)
        with path.open('rb') as f:
            if hashlib.file_digest(f, 'sha256').hexdigest() != spec['sha256']:
                raise ValueError('Toolchain checksum mismatch')
        if zipfile.is_zipfile(path):
            with zipfile.ZipFile(path) as archive:
                archive.extractall(tmp)
        else:
            with tarfile.open(path) as archive:
                archive.extractall(tmp, filter='data')
        folder = next(Path(tmp).glob('*/bin/xtensa-esp-elf-gcc*')).parent.parent
        folder.rename(TOOLS)


def ram_image(code, entry):
    if not code or len(code) > 65536 or len(code) % 4 or entry % 4 or not BASE <= entry < BASE + len(code):
        raise ValueError('Invalid IRAM segment or entry')
    # ESP extended header, DIO, 4 MB, 40 MHz, S3 chip ID 9, SHA256.
    header = struct.pack('<BBBBIB3xHBHH4xB', 0xe9, 1, 2, 0x20, entry, 0xee, 9, 0, 0, 65535, 1)
    data = header + struct.pack('<II', BASE, len(code)) + code
    checksum = 0xef
    for byte in code:
        checksum ^= byte
    data += bytes((15 - len(data)) % 16) + bytes([checksum])
    return data + hashlib.sha256(data).digest()


def emit(compiler, source, work):
    modules = [ROOT / 'modules' / (name + '.npp') for name in ('gpio', 'timer', 'pwm')]
    combined = work / 'unit.npp'
    combined.write_text('\n'.join(p.read_text(encoding='utf8') for p in modules + [source]), encoding='utf8')
    code = subprocess.check_output([compiler, 'emit-embedded-c', combined])
    if b'void npp_fw_run(void) {' not in code:
        raise ValueError('Expected fn run() without parameters')
    (work / 'unit.c').write_bytes(code)


def build(compiler, source, output):
    def tool(name):
        binary = 'xtensa-esp32s3-elf-' + name
        found = shutil.which(binary, path=str(TOOLS / 'bin')) or shutil.which(binary)
        if not found:
            raise RuntimeError('Install Xtensa GCC from Studio or run native.py --install')
        return found

    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as temp:
        work = Path(temp)
        emit(compiler, source, work)
        elf = work / 'program.elf'
        subprocess.run([tool('gcc'), '-mabi=call0', '-mtext-section-literals',
                        '-ffreestanding', '-nostdlib', '-Os', '-g', '-ffunction-sections',
                        '-Wl,--gc-sections', '-T', ROOT / 's3.ld', ROOT / 'start.S',
                        ROOT / 's3.c', work / 'unit.c', '-o', elf], check=True)
        raw = work / 'iram'
        subprocess.run([tool('objcopy'), '-O', 'binary', '-j', '.text', elf, raw], check=True)
        entry = struct.unpack_from('<I', elf.read_bytes(), 24)[0]
        code = raw.read_bytes()
        image = work / 'program.ram.bin'
        image.write_bytes(ram_image(code, entry))
        for file in (elf, image):
            os.replace(file, output / file.name)
        print(f'IRAM {len(code)}/65536 bytes | RAM image {(output / image.name).stat().st_size} bytes')
        print('RAM ONLY. Do not write to flash.', output.resolve())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', nargs='?', type=Path, default=ROOT / 'blink.npp')
    parser.add_argument('--compiler', default=os.environ.get('NPP_COMPILER', 'npp'))
    parser.add_argument('--out', type=Path, default=Path('build/s3'))
    parser.add_argument('--install', action='store_true')
    args = parser.parse_args()
    if args.install:
        install()
    else:
        build(args.compiler, args.source, args.out)


if __name__ == '__main__':
    main()
