"""Experimental embedded CLI: RAM builds or ESP-IDF project operations."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from datetime import datetime, timezone

from native import PROFILES, build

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
    candidate = path / "firmware/npp-idf"
    if (candidate / "CMakeLists.txt").is_file():
        path = candidate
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
    if not any(lo == 0 for lo, _ in ranges) or not any(lo == 0x8000 for lo, _ in ranges) or not any(lo >= 0x10000 for lo, _ in ranges):
        raise ValueError("Expected complete bootloader, partition table and app image")
    return sorted(images)


def flash(project, port):
    images = validate_flash_map(project)
    # Back up before writing. A second read must match exactly.
    esptool = [sys.executable, "-m", "esptool", "--chip", "esp32s3", "--port", port]
    info = subprocess.check_output(esptool + ["flash-id"], text=True)
    if "Detected flash size: 4MB" not in info:
        raise ValueError("Expected detected 4 MB ESP32-S3 flash")
    backup_dir = project / "backups"
    backup_dir.mkdir(exist_ok=True)
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
    backup = backup_dir / ("esp32s3-" + stamp + ".bin")
    subprocess.run(esptool + ["read-flash", "0", "0x400000", str(backup)], check=True)
    if backup.stat().st_size != S3_CAPACITY:
        raise ValueError("Incomplete backup; refusing to flash")
    with tempfile.TemporaryDirectory() as tmp:
        verify = Path(tmp) / "verify.bin"
        subprocess.run(esptool + ["read-flash", "0", "0x400000", str(verify)], check=True)
        if backup.read_bytes() != verify.read_bytes():
            raise ValueError("Backup verification failed; refusing to flash")
    print("Verified backup:", backup, flush=True)
    # Write exactly the validated images, rather than asking IDF to rebuild.\n    command = esptool + ["write-flash", "--flash-size", "4MB"]\n    for offset, path in images:\n        command.extend([hex(offset), str(path)])\n    subprocess.run(command, check=True)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True)
    sub = parser.add_subparsers(dest="action", required=True)
    sub.add_parser("boards")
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
    args = parser.parse_args(argv)
    if args.action == "boards":
        for name, profile in PROFILES.items():
            print(name, profile["arch"], "RAM" + (" + experimental IDF" if name == "esp32s3" else ""))
        return
    if args.action == "build" and args.ram:
        build(args.compiler, args.ram.resolve(), args.out.resolve(), args.board)
        return
    project = project_root(args.project)
    idf = idf_command()
    if args.action == "build":
        if args.board != "esp32s3":
            parser.error("IDF project mode currently supports ESP32-S3 only")
        env = dict(os.environ, NPP_COMPILER=str(Path(args.compiler).resolve()))
        subprocess.run(idf + ["set-target", args.board], cwd=project, env=env, check=True)
        subprocess.run(idf + ["build"], cwd=project, env=env, check=True)
    elif args.action == "flash":
        if not args.confirm:
            parser.error("Flash replaces the existing layout. Use --confirm to authorize after reviewing recovery instructions.")
        flash(project, args.port)
    else:
        subprocess.run(idf + ["-p", args.port, "monitor"], cwd=project, check=True)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        sys.exit("embedded: " + str(error))
