"""Experimental embedded CLI: RAM builds or ESP-IDF project operations."""
import argparse
import hashlib
import json
import re
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from datetime import datetime, timezone

from native import PROFILES, build
from embedded_debug import debug, print_report
from simulator import run_simulation

S3_CAPACITY = 4 * 1024 * 1024


def idf_command():
    root = os.environ.get("IDF_PATH")
    if not root:
        raise ValueError("Activate the ESP-IDF environment first")
    script = Path(root) / "tools/idf.py"
    if not script.is_file():
        raise ValueError("IDF_PATH does not contain tools/idf.py")
    return [sys.executable, str(script)]


def project_root(path):
    path = path.resolve()
    # Permit the Pult checkout root or its native IDF project directory.
    for relative in ("firmware/native", "firmware/npp-idf"):
        candidate = path / relative
        if (candidate / "CMakeLists.txt").is_file():
            path = candidate
            break
    if not (path / "CMakeLists.txt").is_file():
        raise ValueError("Select an ESP-IDF project with --project")
    return path


def validate_flash_map(project):
    root = (project / "build").resolve()
    data = json.loads((root / "flasher_args.json").read_text(encoding="utf-8"))
    if data.get("extra_esptool_args", {}).get("chip") != "esp32s3":
        raise ValueError("Only ESP32-S3 IDF flash is supported")
    files = data.get("flash_files")
    if not isinstance(files, dict) or not files:
        raise ValueError("Missing flash image map; build first")
    ranges = []
    images = []
    for address, name in files.items():
        offset = int(address, 0)
        if not isinstance(name, str) or Path(name).is_absolute():
            raise ValueError("Invalid image path")
        path = (root / name).resolve()
        path.relative_to(root)
        size = path.stat().st_size
        if path.suffix != ".bin" or not path.is_file() or size <= 0 or offset < 0 or offset % 4096 or offset + size > S3_CAPACITY:
            raise ValueError("Image outside aligned 4 MiB flash range")
        if any(offset < hi and lo < offset + size for lo, hi in ranges):
            raise ValueError("Overlapping image ranges")
        ranges.append((offset, offset + size))
        images.append((offset, path))
    by_offset = dict(images)
    if 0 not in by_offset or 0x8000 not in by_offset:
        raise ValueError("Expected complete bootloader and partition table")
    app = data.get("app", {})
    app_offset = int(str(app.get("offset", "0x10000")), 0)
    if app_offset < 0x10000 or app_offset not in by_offset:
        raise ValueError("Expected application image")
    for offset in (0, app_offset):
        with by_offset[offset].open("rb") as stream:
            header = stream.read(24)
        if len(header) != 24 or header[0] != 0xE9 or int.from_bytes(header[12:14], "little") != 9:
            raise ValueError("Image header is not ESP32-S3")
        if header[3] >> 4 != 2:
            raise ValueError("Image header does not declare 4 MiB flash")
    return sorted(images)


def probe_identity(text):
    size = re.search(r"Detected flash size:\s*4\s*MB\b", text, re.I)
    mac = re.search(r"\bMAC:\s*((?:[0-9a-f]{2}:){5}[0-9a-f]{2})\b", text, re.I)
    if not size or not mac:
        raise ValueError("Expected 4 MiB flash and verified MAC")
    return mac.group(1).lower()


def flash(project, port, expected_mac=None):
    images = validate_flash_map(project)
    # Keep a snapshot of the validated images. Never rebuild during flash.
    esptool = [sys.executable, "-m", "esptool", "--chip", "esp32s3", "--port", port]
    probe = esptool + ["--after", "no-reset", "flash-id"]
    mac = probe_identity(subprocess.check_output(probe, text=True))
    if expected_mac and mac != expected_mac.lower():
        raise ValueError("Selected board identity changed")
    backup_dir = project / "backups"
    backup_dir.mkdir(exist_ok=True)
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
    backup = backup_dir / ("esp32s3-" + stamp + ".bin")
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        staged = []
        for offset, path in images:
            copy = work / (hex(offset) + ".bin")
            copy.write_bytes(path.read_bytes())
            staged.append((offset, copy))
        # Two complete independent reads before any write.
        read = esptool + ["--after", "no-reset", "read-flash", "0", "0x400000"]
        partial = backup.with_suffix(".partial")
        subprocess.run(read + [str(partial)], check=True)
        if partial.stat().st_size != S3_CAPACITY:
            raise ValueError("Incomplete backup; refusing to flash")
        verify = work / "verify.bin"
        subprocess.run(read + [str(verify)], check=True)
        data = partial.read_bytes()
        if data != verify.read_bytes():
            raise ValueError("Backup verification failed; refusing to flash")
        if probe_identity(subprocess.check_output(probe, text=True)) != mac:
            raise ValueError("Board changed during backup; refusing to flash")
        partial.rename(backup)
        backup.with_suffix(".bin.json").write_text(json.dumps({
            "chip": "esp32s3", "mac": mac, "size": len(data),
            "sha256": hashlib.sha256(data).hexdigest(),
        }, indent=2) + "\n", encoding="utf-8")
        print("Verified backup:", backup, flush=True)
        command = esptool + ["write-flash", "--flash-size", "4MB"]
        for offset, path in staged:
            command.extend([hex(offset), str(path)])
        subprocess.run(command, check=True)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True)
    sub = parser.add_subparsers(dest="action", required=True)
    sub.add_parser("boards")
    sim = sub.add_parser("simulate")
    sim.add_argument("--source", type=Path, required=True)
    sim.add_argument("--steps", type=int, default=500)
    sim.add_argument("--cc")
    info = sub.add_parser("inspect")
    info.add_argument("--elf", type=Path, required=True)
    info.add_argument("--max-load-file", type=int, help="CI budget in bytes for file-backed segments")
    info.add_argument("--max-load-memory", type=int, help="CI budget in bytes for mapped segments")
    dbg = sub.add_parser("debug")
    dbg.add_argument("--elf", type=Path, required=True)
    dbg.add_argument("--gdb")
    dbg.add_argument("--gdb-port", type=int, default=3333)
    dbg.add_argument("--batch", action="store_true")
    dbg.add_argument("--confirm", action="store_true", help="Allow debugger to halt the connected MCU")
    b = sub.add_parser("build")
    b.add_argument("--board", choices=PROFILES, default="esp32s3")
    b.add_argument("--project", type=Path, default=Path.cwd())
    b.add_argument("--ram", type=Path, help="Build RAM-only source, never flash it")
    b.add_argument("--out", type=Path, default=Path("build/embedded"))
    for name in ("flash", "monitor"):
        p = sub.add_parser(name)
        p.add_argument("--port", required=True)
        p.add_argument("--project", type=Path, default=Path.cwd())
        if name == "flash":
            p.add_argument("--confirm", action="store_true", help="Allow replacement of the existing flash layout after backup")
            p.add_argument("--expected-mac", help="Refuse to flash if the probed board differs")
    args = parser.parse_args(argv)
    if args.action == "simulate":
        run_simulation(args.compiler, args.source, args.steps, args.cc)
        return
    if args.action == "inspect":
        print_report(args.elf, args.max_load_file, args.max_load_memory)
        return
    if args.action == "debug":
        if not args.confirm:
            parser.error("Debugger may halt the connected MCU; use --confirm")
        debug(args.elf, args.gdb, args.gdb_port, args.batch)
        return
    if args.action == "boards":
        for name, profile in PROFILES.items():
            print(name, profile["arch"], "RAM" + (" + experimental IDF" if name == "esp32s3" else ""))
        return
    if args.action == "build" and args.ram:
        build(args.compiler, args.ram.resolve(), args.out.resolve(), args.board)
        return
    project = project_root(args.project)
    if args.action == "build":
        idf = idf_command()
        if args.board != "esp32s3":
            parser.error("IDF project mode currently supports ESP32-S3 only")
        env = dict(os.environ, NPP_COMPILER=str(Path(args.compiler).resolve()))
        env.setdefault("NPP_SDK_ROOT", str(Path(__file__).resolve().parents[1]))
        subprocess.run(idf + ["set-target", args.board], cwd=project, env=env, check=True)
        subprocess.run(idf + ["build"], cwd=project, env=env, check=True)
    elif args.action == "flash":
        if not args.confirm:
            parser.error("Flash replaces the existing layout. Use --confirm to authorize after reviewing recovery instructions.")
        flash(project, args.port, args.expected_mac)
    else:
        subprocess.run(idf_command() + ["-p", args.port, "monitor"], cwd=project, check=True)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        sys.exit("embedded: " + str(error))
