"""Read ELF32 load segments and launch a user-selected embedded GDB."""
import json
from pathlib import Path
import shutil
import struct
import subprocess

MACHINES = {94: "xtensa", 243: "riscv32"}


def inspect(path):
    with Path(path).open("rb") as stream:
        data = stream.read(64 * 1024 * 1024 + 1)
    if len(data) > 64 * 1024 * 1024:
        raise ValueError("ELF exceeds inspection limit (64 MiB)")
    if len(data) < 52 or data[:6] != b"\x7fELF\x01\x01":
        raise ValueError("Expected a little-endian ELF32 image")
    h = struct.unpack_from("<16sHHIIIIIHHHHHH", data)
    _, elf_type, machine, version, entry, phoff, _, _, ehsize, phentsize, phnum, *_ = h
    if elf_type != 2 or machine not in MACHINES or version != 1 or ehsize != 52 or phentsize != 32:
        raise ValueError("Unsupported embedded executable")
    if not phnum or phnum > 128 or phoff < ehsize or phoff + phnum * phentsize > len(data):
        raise ValueError("Invalid program header table")
    segments = []
    for i in range(phnum):
        kind, offset, virtual, physical, filesz, memsz, flags, alignment = struct.unpack_from("<IIIIIIII", data, phoff + i * phentsize)
        if kind != 1:
            continue
        if filesz > memsz or offset + filesz > len(data) or virtual + memsz > 2**32 or physical + memsz > 2**32:
            raise ValueError("Invalid load segment")
        if not memsz:
            continue
        segments.append({"address": hex(virtual), "physical": hex(physical),
                         "file_bytes": filesz, "memory_bytes": memsz,
                         "zero_fill_bytes": memsz - filesz,
                         "permissions": "".join(ch for ch, bit in (("r", 4), ("w", 2), ("x", 1)) if flags & bit)})
    if not segments:
        raise ValueError("No loadable segments")
    executable = sum(x["memory_bytes"] for x in segments if "x" in x["permissions"])
    writable = sum(x["memory_bytes"] for x in segments if "w" in x["permissions"])
    zero_fill = sum(x["zero_fill_bytes"] for x in segments)
    warnings = ["Writable and executable load segment" for x in segments if "w" in x["permissions"] and "x" in x["permissions"]]
    return {"executable_segment_bytes": executable, "writable_segment_bytes": writable,
            "zero_fill_bytes": zero_fill, "warnings": warnings,
            "architecture": MACHINES[machine], "entry": hex(entry),
            "elf_bytes": len(data), "load_file_bytes": sum(x["file_bytes"] for x in segments),
            "load_memory_bytes": sum(x["memory_bytes"] for x in segments),
            "segments": segments}


def debug(path, gdb=None, port=3333, batch=False):
    report = inspect(path)
    if not 1 <= port <= 65535:
        raise ValueError("Invalid local GDB port")
    tool = gdb or ("xtensa-esp-elf-gdb" if report["architecture"] == "xtensa" else "riscv32-esp-elf-gdb")
    executable = shutil.which(tool)
    if not executable:
        raise ValueError("GDB not found. Activate ESP-IDF or supply --gdb")
    command = [executable, "-nx", "-q"]
    if batch:
        command.append("--batch")
    command.extend(["-iex", "set auto-load off", str(Path(path).resolve()),
                    "-ex", f"target extended-remote localhost:{port}"])
    if batch:
        command.extend(["-ex", "info registers", "-ex", "bt", "-ex", "detach"])
    subprocess.run(command, check=True)


def budget(path, max_file=None, max_memory=None):
    report = inspect(path)
    limits = {"load_file_bytes": max_file, "load_memory_bytes": max_memory}
    for key, limit in limits.items():
        if limit is not None and (not isinstance(limit, int) or limit < 1):
            raise ValueError("Budget must be a positive byte count")
    report["budget"] = {key: {"limit_bytes": limit, "used_bytes": report[key],
                              "remaining_bytes": limit-report[key], "pass": report[key] <= limit}
                        for key, limit in limits.items() if limit is not None}
    report["budget_pass"] = all(item["pass"] for item in report["budget"].values())
    return report


def print_report(path, max_file=None, max_memory=None):
    report = budget(path, max_file, max_memory)
    print(json.dumps(report, indent=2))
    if not report["budget_pass"]:
        raise ValueError("ELF exceeds static segment budget")
