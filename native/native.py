"""N++ ESP32 RAM build driver. No serial or flash operations."""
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
PROFILES = json.loads((ROOT / 'profiles.json').read_text())


RISCV = TOOLS.with_name('riscv32-14.2.0_20251107')


def install(rv=False):
    folder_root = RISCV if rv else TOOLS
    manifest = 'riscv-tools.json' if rv else 'toolchains.json'
    prefix = 'riscv32-esp-elf' if rv else 'xtensa-esp-elf'
    machine = platform.machine().lower()
    arm = machine in ('arm64', 'aarch64')
    if machine not in ('arm64', 'aarch64', 'amd64', 'x86_64'):
        raise ValueError('Unsupported host architecture')
    key = {'Darwin': 'macos-arm64' if arm else 'macos',
           'Linux': 'linux-arm64' if arm else 'linux-amd64',
           'Windows': 'win64'}[platform.system()]
    spec = json.loads((ROOT / manifest).read_text())[key]
    folder_root.parent.mkdir(parents=True, exist_ok=True)
    if folder_root.exists():
        print('Already installed:', folder_root)
        return
    with tempfile.TemporaryDirectory(dir=folder_root.parent) as tmp:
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
        folder = next(Path(tmp).glob(f'*/bin/{prefix}-gcc*')).parent.parent
        folder.rename(folder_root)


def ram_image(code, entry, target='esp32s3'):
    profile = PROFILES[target]
    base = int(profile['iram'], 0)
    if not code or len(code) > 65536 or len(code) % 4 or entry % 4 or not base <= entry < base + len(code):
        raise ValueError('Invalid IRAM segment or entry')
    # ESP extended header, DIO, 4 MB, 40 MHz, profile chip ID, SHA256.
    header = struct.pack('<BBBBIB3xHBHH4xB', 0xe9, 1, 2, 0x20, entry, 0xee, profile["chip_id"], 0, 0, 65535, 1)
    data = header + struct.pack('<II', base, len(code)) + code
    checksum = 0xef
    for byte in code:
        checksum ^= byte
    data += bytes((15 - len(data)) % 16) + bytes([checksum])
    return data + hashlib.sha256(data).digest()


def emit(compiler, source, work, target='esp32s3'):
    modules = [ROOT / 'modules' / (name + '.npp') for name in ('gpio', 'timer', 'pwm', 'uart', 'spi', 'i2c', 'codec')]
    if target != 'esp32s3':
        modules = [ROOT / 'modules/timer.npp', ROOT / 'modules/codec.npp']
    combined = work / 'unit.npp'
    # Resolve relative imports against each original file, including the user source.
    paths = [path.resolve().as_posix() for path in modules + [source]]
    if any(any(c in path for c in ('"', chr(10), chr(13), chr(92))) for path in paths):
        raise ValueError('Unsupported character in source path')
    combined.write_text(''.join(f'import "{path}"\n' for path in paths), encoding='utf8')
    code = subprocess.check_output([compiler, 'emit-embedded-c', combined])
    if b'void npp_fw_run(void) {' not in code:
        raise ValueError('Expected fn run() without parameters')
    (work / 'unit.c').write_bytes(code)


def build(compiler, source, output, target='esp32s3'):
    profile = PROFILES[target]
    rv = profile['arch'] != 'xtensa'
    prefix = 'riscv32-esp-elf-' if rv else f'xtensa-{target}-elf-'
    tools = RISCV if rv else TOOLS
    def tool(name):
        binary = prefix + name
        found = shutil.which(binary, path=str(tools / 'bin')) or shutil.which(binary)
        if not found:
            raise RuntimeError(f'Install tools with native.py --target {target} --install')
        return found

    if target != 'esp32s3' and source.name in ('blink.npp', 'buses.npp') and source.resolve().parent == ROOT:
        raise ValueError('This example requires S3. Open heartbeat.npp for other chips.')
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as temp:
        work = Path(temp)
        emit(compiler, source, work, target)
        layout = (ROOT / 's3.ld').read_text().replace('0x40380000', profile['iram']).replace('0x3fca0000', profile['dram'])
        linker = work / 'ram.ld'
        linker.write_text(layout)
        flags = (['-march=' + profile['arch'], '-mabi=ilp32', '-msmall-data-limit=0', '-mno-relax']
                 if rv else ['-mabi=call0', '-mtext-section-literals'])
        startup = ROOT / ('rv.S' if rv else 'start.S')
        hal = [ROOT / 's3.c'] if target == 'esp32s3' else []
        elf = work / 'program.elf'
        subprocess.run([tool('gcc'), *flags,
                        '-ffreestanding', '-nostdlib', '-Os', '-g', '-ffunction-sections',
                        '-Wl,--gc-sections', '-T', linker, startup,
                        ROOT / 'counter.c', *hal, work / 'unit.c', '-o', elf], check=True)
        raw = work / 'iram'
        subprocess.run([tool('objcopy'), '-O', 'binary', '-j', '.text', elf, raw], check=True)
        entry = struct.unpack_from('<I', elf.read_bytes(), 24)[0]
        code = raw.read_bytes()
        image = work / 'program.ram.bin'
        image.write_bytes(ram_image(code, entry, target))
        for file in (elf, image):
            os.replace(file, output / file.name)
        print(f'IRAM {len(code)}/65536 bytes | RAM image {(output / image.name).stat().st_size} bytes')
        print('RAM ONLY. Do not write to flash.', output.resolve())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', nargs='?', type=Path, default=None)
    parser.add_argument('--compiler', default=os.environ.get('NPP_COMPILER', 'npp'))
    parser.add_argument('--out', type=Path, default=None)
    parser.add_argument('--target', choices=PROFILES, default='esp32s3')
    parser.add_argument('--install', action='store_true')
    args = parser.parse_args()
    if args.install:
        install(PROFILES[args.target]["arch"] != "xtensa")
    else:
        example = 'blink.npp' if args.target == 'esp32s3' else 'heartbeat.npp'
        directory = 's3' if args.target == 'esp32s3' else args.target
        build(args.compiler, args.source or ROOT / example, args.out or Path('build') / directory, args.target)


if __name__ == '__main__':
    main()
