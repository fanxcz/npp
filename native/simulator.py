"""Compile trusted N++ firmware against a deterministic, host-only HAL."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent


def simulate(compiler, source, steps=500, cc=None):
    if not 1 <= steps <= 10000:
        raise ValueError("Simulation steps must be between 1 and 10000")
    host = shutil.which(cc or os.environ.get("CC", "cc")) or (shutil.which("clang") if not cc else None)
    if not host:
        raise ValueError("Host C compiler not found; supply --cc")
    env = dict(os.environ, NPP_STD_DIR=str(ROOT / "idf/stdlib"))
    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        generated = work / "firmware.c"
        generated.write_bytes(subprocess.check_output(
            [compiler, "emit-embedded-c", str(Path(source).resolve())], env=env, timeout=30))
        executable = work / ("model.exe" if os.name == "nt" else "model")
        subprocess.run([host, "-std=c11", "-Wall", "-Wextra", "-Werror",
                        str(generated), str(ROOT / "simulator_hal.c"), "-o", str(executable)],
                       check=True, timeout=30)
        result = subprocess.run([str(executable), str(steps)], capture_output=True,
                                text=True, timeout=10)
        events = [json.loads(line) for line in result.stdout.splitlines()]
        return events, result.returncode


def run_simulation(compiler, source, steps, cc):
    events, status = simulate(compiler, source, steps, cc)
    for event in events:
        print(json.dumps(event))
    if status:
        raise ValueError(f"Peripheral model stopped with status {status}")
