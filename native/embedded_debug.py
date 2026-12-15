"""Read ELF32 load segments and launch a user-selected embedded GDB."""
import json
from pathlib import Path
import shutil
import struct
import subprocess

MACHINES = {94: "xtensa", 243: "riscv32"}


def inspect(path):
    data = Path(path).read_bytes()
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
        if filesz > memsz or offset + filesz > len(data) or virtual + memsz > 2**32:
            raise ValueError("Invalid load segment")
        if not memsz:
            continue
        segments.append({"address": hex(virtual), "physical": hex(physical),
                         "file_bytes": filesz, "memory_bytes": memsz,
                         "zero_fill_bytes": memsz - filesz,
                         "permissions": "".join(ch for ch, bit in (("r", 4), ("w", 2), ("x", 1)) if flags & bit)})
    if not segments:
        raise ValueError("No loadable segments")
    return {"architecture": MACHINES[machine], "entry": hex(entry),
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


def print_report(path):
    print(json.dumps(inspect(path), indent=2))
