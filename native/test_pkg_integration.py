from pathlib import Path
import hashlib
import subprocess
import sys
import tempfile

compiler = str(Path(sys.argv[1]).resolve())


def run(*args, cwd):
    subprocess.run([compiler, *map(str, args)], cwd=cwd, check=True)


with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    lib, app = root / "demo", root / "app"
    for folder, name in [(lib, "demo"), (app, "app")]:
        (folder / "src").mkdir(parents=True)
        (folder / "npp.toml").write_text(
            f'[package]\nname = "{name}"\nversion = "1.0.0"\n[build]\nentry = "src/main.npp"\n',
            encoding="utf-8")
    (lib / "src/main.npp").write_text("fn demo() -> i64 {\n    return 42\n}\n")
    (app / "src/main.npp").write_text("fn main() -> i64 {\n    return 0\n}\n")
    run("pkg", "publish", cwd=lib)
    archive = lib / "dist/demo-1.0.0.nxpkg"
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    run("pkg", "archive", "install", archive, "--sha256", digest, cwd=app)
    run("pkg", "verify", cwd=app)
    assert (app / "vendor/demo/src/main.npp").is_file()
    assert (app / "npp.lock").is_file()
print("PASS: native publish, verified archive install, lockfile verification")
