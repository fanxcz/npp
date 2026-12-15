"""Fail closed unless the exact main commit passed every required workflow."""
import json
import os
import subprocess

REQUIRED = (
    "build", "N++ Studio desktop", "JIT adapter", "SDL runtime",
    "Native S3 RAM", "no LLVM toolchain", "ESP32 firmware demo",
)

def api(path):
    return json.loads(subprocess.check_output(["gh", "api", path], text=True))

def main():
    repo = os.environ["GITHUB_REPOSITORY"]
    sha = os.environ["GITHUB_SHA"]
    if os.environ["GITHUB_REF"] != "refs/heads/main":
        raise SystemExit("Release must originate from main")
    if api(f"repos/{repo}/branches/main")["commit"]["sha"] != sha:
        raise SystemExit("main has moved; build the current revision")
    runs = api(f"repos/{repo}/actions/runs?head_sha={sha}&event=push&per_page=100")["workflow_runs"]
    missing = []
    for name in REQUIRED:
        matching = [r for r in runs if r["name"] == name and r["head_sha"] == sha]
        newest = max(matching, key=lambda r: r["id"], default=None)
        if not newest or newest["status"] != "completed" or newest["conclusion"] != "success":
            missing.append(name)
    if missing:
        raise SystemExit("Release blocked by missing or non-green checks: " + ", ".join(missing))
    print("All required exact-main workflows succeeded.")

if __name__ == "__main__":
    main()
