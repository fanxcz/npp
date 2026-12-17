#!/usr/bin/env python3
"""Verify the compiler version against the latest documented release.

Reads ``project(npp VERSION x.y.z)`` from CMakeLists.txt and the newest
``docs/releases/v*.md`` page, then fails when the project claims a version
that has no release notes or is older than the documented one.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CMAKE_PROJECT_RE = re.compile(r"project\(npp\s+VERSION\s+(\d+\.\d+\.\d+)", re.IGNORECASE)
RELEASE_RE = re.compile(r"v(\d+\.\d+\.\d+)(?:-[0-9A-Za-z]+(?:[.-][0-9A-Za-z]+)*)?")


def read_version(path: Path) -> str:
    try:
        text = path.read_text(encoding="utf-8")
    except OSError as exc:
        raise SystemExit(f"cannot read {path}: {exc}")
    match = CMAKE_PROJECT_RE.search(text)
    if not match:
        raise SystemExit(f"no project(npp VERSION x.y.z) found in {path}")
    return match.group(1)


def main() -> int:
    releases = []
    for path in (ROOT / "docs" / "releases").glob("v*.md"):
        match = RELEASE_RE.fullmatch(path.stem)
        if not match:
            print(f"FAIL invalid release notes filename: {path.name}", file=sys.stderr)
            return 1
        # CMake's project version has no prerelease suffix.
        releases.append(tuple(map(int, match.group(1).split("."))))
    if not releases:
        print("FAIL no documented releases", file=sys.stderr)
        return 1
    sources = {
        "compiler (CMakeLists.txt)": read_version(ROOT / "CMakeLists.txt"),
        "latest release notes": ".".join(map(str, max(releases))),
    }
    unique = set(sources.values())
    if len(unique) != 1:
        for name, version in sources.items():
            print(f"  {name}: {version}", file=sys.stderr)
        print("FAIL versions disagree", file=sys.stderr)
        return 1
    cmake = (ROOT / 'CMakeLists.txt').read_text(encoding='utf-8')
    release = re.search(r'^set\(NPP_RELEASE_VERSION "([^"\n]+)"\)', cmake, re.M)
    if not release:
        print('FAIL missing NPP_RELEASE_VERSION', file=sys.stderr)
        return 1
    base = sources['compiler (CMakeLists.txt)']
    version = release[1].replace('${PROJECT_VERSION}', base)
    tag = 'v' + version
    parsed = RELEASE_RE.fullmatch(tag)
    if not parsed or parsed[1] != base or not (ROOT / 'docs/releases' / (tag + '.md')).is_file():
        print(f'FAIL no matching release notes for {tag} (project {base})', file=sys.stderr)
        return 1
    if f'# N++ {version}' not in (ROOT / 'README.md').read_text(encoding='utf-8').splitlines():
        print(f'FAIL README must identify N++ {version}', file=sys.stderr)
        return 1
    print(f'versions OK: {version}')

    # Every stdlib module must have a matching docs/std page.
    stdlib = ROOT / "stdlib"
    docs_std = ROOT / "docs" / "std"
    missing = [
        f"stdlib/{p.name}"
        for p in sorted(stdlib.glob("*.npp"))
        if not (docs_std / f"{p.stem}.md").is_file()
    ]
    if missing:
        for item in missing:
            print(f"FAIL missing docs page for {item}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
