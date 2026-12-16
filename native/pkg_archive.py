"""N++ package catalog and verified .nxpkg installer.

No remote execution or package build hooks.
Use an independently trusted SHA-256 or reviewed local catalog.
"""
import argparse
import hashlib
import io
import json
from pathlib import Path, PurePosixPath
import re
import shutil
import stat
import subprocess
import tempfile
import tomllib
import zipfile

MAX_ARCHIVE = 32 * 1024 * 1024
MAX_EXPANDED = 128 * 1024 * 1024
MAX_MEMBERS = 4096
NAME = re.compile(r"[A-Za-z0-9_-]{1,64}\Z")
VERSION = re.compile(r"[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9.-]+)?\Z")
DIGEST = re.compile(r"[a-f0-9]{64}\Z")
ROOTS = {"npp.toml", "src", "assets", "scenes", "vendor", "docs"}
RESERVED = {"CON", "PRN", "AUX", "NUL"} | {f"{prefix}{n}" for prefix in ("COM", "LPT") for n in range(1, 10)}


def read_limited(path):
    with Path(path).open("rb") as stream:
        raw = stream.read(MAX_ARCHIVE + 1)
    if len(raw) > MAX_ARCHIVE:
        raise ValueError("archive exceeds 32 MiB")
    return raw


def member_path(name):
    if not name or "\\" in name or ":" in name or name.startswith("/"):
        raise ValueError("unsafe archive path")
    path = PurePosixPath(name.rstrip("/"))
    if not path.parts or path.parts[0] not in ROOTS:
        raise ValueError("unexpected archive root")
    if any(p in ("", ".", "..") or p.endswith((" ", ".")) or
           p.split(".")[0].upper() in RESERVED or
           any(ord(c) < 32 or c in '<>:"|?*' for c in p)
           for p in name.removesuffix("/").split("/")):
        raise ValueError("unsafe archive path")
    if path.parts[0] == "npp.toml" and len(path.parts) != 1:
        raise ValueError("manifest must be a file")
    return path


def inspect(raw):
    with zipfile.ZipFile(io.BytesIO(raw)) as archive:
        members = archive.infolist()
        if len(members) > MAX_MEMBERS or sum(m.file_size for m in members) > MAX_EXPANDED:
            raise ValueError("archive expansion limit exceeded")
        seen = set()
        for m in members:
            # ZipInfo normalizes backslashes on Windows and truncates at NUL.
            # Validate the original spelling before trusting the extraction path.
            path = member_path(m.orig_filename)
            key = path.as_posix().casefold()
            if key in seen:
                raise ValueError("duplicate or case-colliding archive member")
            seen.add(key)
            mode = (m.external_attr >> 16) & 0xFFFF
            kind = stat.S_IFMT(mode)
            if kind not in (0, stat.S_IFREG, stat.S_IFDIR) or m.flag_bits & 1:
                raise ValueError("links, special files and encrypted members are forbidden")
        manifest = archive.getinfo("npp.toml")
        if manifest.is_dir() or manifest.file_size > 65536:
            raise ValueError("invalid package manifest")
        meta = tomllib.loads(archive.read(manifest).decode("utf-8"))
        pkg = meta.get("package", {})
        if not isinstance(pkg, dict):
            raise ValueError("invalid package table")
        name, version = pkg.get("name"), pkg.get("version")
        if not isinstance(name, str) or not NAME.fullmatch(name):
            raise ValueError("invalid package name")
        if not isinstance(version, str) or not VERSION.fullmatch(version):
            raise ValueError("invalid exact package version")
        return {"name": name, "version": version,
                "sha256": hashlib.sha256(raw).hexdigest(),
                "archive_bytes": len(raw), "files": len(members)}


def install(archive_path, expected, compiler, project, name=None, version=None):
    if not isinstance(expected, str) or not DIGEST.fullmatch(expected):
        raise ValueError("expected trusted lowercase SHA-256")
    raw = read_limited(archive_path)
    if hashlib.sha256(raw).hexdigest() != expected:
        raise ValueError("archive SHA-256 mismatch")
    meta = inspect(raw)
    if name is not None and (meta["name"], meta["version"]) != (name, version):
        raise ValueError("archive identity differs from catalog")
    project = Path(project).resolve()
    if not (project / "npp.toml").is_file():
        raise ValueError("project must contain npp.toml")
    executable = shutil.which(str(compiler))
    if not executable:
        raise ValueError("N++ compiler not found")
    # Extraction occurs only inside a fresh temporary directory. The existing
    # native pkg add command handles manifest/lockfile updates and rollback.
    with tempfile.TemporaryDirectory(prefix="npp-package-") as directory:
        root = Path(directory)
        with zipfile.ZipFile(io.BytesIO(raw)) as archive:
            for member in archive.infolist():
                target = root.joinpath(*member_path(member.filename).parts)
                if member.is_dir():
                    target.mkdir(parents=True, exist_ok=True)
                else:
                    target.parent.mkdir(parents=True, exist_ok=True)
                    with archive.open(member) as source, target.open("xb") as out:
                        shutil.copyfileobj(source, out)
        subprocess.run([executable, "pkg", "add", str(root)], cwd=project, check=True)
        subprocess.run([executable, "pkg", "verify"], cwd=project, check=True)
    return meta


def catalog(directory):
    root = Path(directory).resolve()
    packages = []
    identities = set()
    for path in sorted(root.glob("*.nxpkg")):
        if path.is_symlink() or not path.is_file():
            raise ValueError("catalog archives must be regular files")
        meta = inspect(read_limited(path))
        identity = (meta["name"], meta["version"])
        if identity in identities:
            raise ValueError("duplicate package name and version")
        identities.add(identity)
        packages.append(dict(meta, file=path.name))
    return {"schema": 1, "packages": packages}


def select(index, name, version):
    if not NAME.fullmatch(name) or not VERSION.fullmatch(version):
        raise ValueError("exact package name and version required")
    data = json.loads(Path(index).read_text(encoding="utf-8"))
    if data.get("schema") != 1:
        raise ValueError("unsupported catalog schema")
    matches = [p for p in data["packages"] if p["name"] == name and p["version"] == version]
    if len(matches) != 1:
        raise ValueError("package not found or duplicate")
    p = matches[0]
    filename = p["file"]
    if not re.fullmatch(r"[A-Za-z0-9_.-]+\.nxpkg", filename) or filename.startswith("."):
        raise ValueError("unsafe catalog filename")
    path = Path(index).resolve().parent / filename
    if path.is_symlink():
        raise ValueError("catalog archive is a symlink")
    return path, p["sha256"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    show = sub.add_parser("inspect")
    show.add_argument("archive")
    idx = sub.add_parser("index")
    idx.add_argument("directory")
    local = sub.add_parser("install")
    local.add_argument("archive")
    local.add_argument("--sha256", required=True)
    get = sub.add_parser("get")
    get.add_argument("index")
    get.add_argument("name")
    get.add_argument("version")
    remote_search = sub.add_parser("search")
    remote_search.add_argument("url")
    remote_search.add_argument("query", nargs="?", default="")
    remote_get = sub.add_parser("fetch")
    remote_get.add_argument("url")
    remote_get.add_argument("name")
    remote_get.add_argument("version")
    for command in (remote_search, remote_get):
        command.add_argument("--index-sha256", required=True)
    for command in (local, get, remote_get):
        command.add_argument("--compiler", default="npp")
        command.add_argument("--project", default=".")
    args = parser.parse_args()
    if args.action == "inspect":
        result = inspect(read_limited(args.archive))
    elif args.action == "index":
        result = catalog(args.directory)
    elif args.action == "install":
        result = install(args.archive, args.sha256, args.compiler, args.project)
    elif args.action == "search":
        from pkg_registry import search
        result = search(args.url, args.index_sha256, args.query)
    elif args.action == "fetch":
        from pkg_registry import get as registry_get
        result = registry_get(args.url, args.index_sha256, args.name, args.version, args.compiler, args.project)
    else:
        path, digest = select(args.index, args.name, args.version)
        result = install(path, digest, args.compiler, args.project, args.name, args.version)
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, OSError, zipfile.BadZipFile, subprocess.CalledProcessError) as error:
        raise SystemExit(f"package: {error}")
