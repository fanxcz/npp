"""Verify exact-main workflow results and stage Studio archives for release."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time

REQUIRED = (
    "build", "N++ Studio desktop", "N++ Studio", "Compiler quality gates", "EasyASM adapter",
    "JIT adapter", "SDL runtime", "Native S3 RAM", "no LLVM toolchain",
    "ESP32 firmware demo", "Offline package catalog", "site",
)
STUDIO = {
    "NppStudio-Setup-Windows-x64": "NppStudio-Setup-Windows-x64.exe",
    "NppStudio-windows-x64": "NppStudio-windows-x64.zip",
    "Studio-preview-ubuntu-latest": "NppStudio-preview-Linux-*.tar.gz",
    "Studio-preview-macos-latest": "NppStudio-preview-Darwin-*.tar.gz",
}

def api(path):
    return json.loads(subprocess.check_output(["gh", "api", path], text=True))

def latest_main(runs, sha, name):
    matching = (r for r in runs if r["name"] == name and r["head_sha"] == sha
                and r.get("head_branch") == "main" and r.get("event") == "push")
    return max(matching, key=lambda r: r["id"], default=None)

def verified_runs(runs, sha):
    result = {}
    missing = []
    for name in REQUIRED:
        newest = latest_main(runs, sha, name)
        if not newest or newest["status"] != "completed" or newest["conclusion"] != "success":
            missing.append(name)
        else:
            result[name] = newest["id"]
    if missing:
        raise ValueError("Missing or non-green checks: " + ", ".join(missing))
    return result

def stage_studio(repo, run_id, output):
    import shutil
    output = Path(output)
    for artifact, pattern in STUDIO.items():
        with tempfile.TemporaryDirectory() as directory:
            subprocess.run(["gh", "run", "download", str(run_id), "--repo", repo,
                            "--name", artifact, "--dir", directory], check=True)
            files = list(Path(directory).glob(pattern))
            if len(files) != 1 or files[0].stat().st_size == 0:
                raise ValueError("Missing or ambiguous Studio artifact: " + artifact)
            path = output / files[0].name
            if path.exists():
                raise ValueError("Duplicate release asset: " + path.name)
            shutil.copyfile(files[0], path)
            with path.open("rb") as stream:
                checksum = hashlib.file_digest(stream, "sha256").hexdigest()
            path.with_name(path.name + ".sha256").write_text(
                f"{checksum}  {path.name}\n", encoding="ascii")

def main():
    repo = os.environ["GITHUB_REPOSITORY"]
    sha = os.environ["GITHUB_SHA"]
    if os.environ["GITHUB_REF"] != "refs/heads/main":
        raise SystemExit("Release must originate from main")
    if api(f"repos/{repo}/branches/main")["commit"]["sha"] != sha:
        raise SystemExit("main has moved; build the current revision")
    deadline = time.monotonic() + 1800
    while True:
        if api(f"repos/{repo}/branches/main")["commit"]["sha"] != sha:
            raise SystemExit("main moved while checking release")
        runs = api(f"repos/{repo}/actions/runs?head_sha={sha}&branch=main&event=push&per_page=100")["workflow_runs"]
        newest = {name: latest_main(runs, sha, name) for name in REQUIRED}
        failed = [name for name, run in newest.items() if run and run["status"] == "completed" and run["conclusion"] not in ("success", "cancelled")]
        if failed:
            raise SystemExit("Release blocked by failed checks: " + ", ".join(failed))
        try:
            verified = verified_runs(runs, sha)
            break
        except ValueError as error:
            if time.monotonic() >= deadline:
                raise SystemExit(str(error))
            print(str(error), flush=True)
            time.sleep(45)
    try:
        stage_studio(repo, verified["N++ Studio desktop"], "artifacts")
    except ValueError as error:
        raise SystemExit("Release blocked: " + str(error))
    print("All required exact-main workflows succeeded; staged Studio packages and installer.")

if __name__ == "__main__":
    main()
