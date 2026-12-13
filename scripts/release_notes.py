#!/usr/bin/env python3
"""Print a release's CHANGELOG section as Markdown for ``gh release`` notes.

The version may be given with or without a leading ``v`` (tags use the latter).
With ``--check``, only existence of the section is verified. Standard library
only, so the release workflow can call it without extra setup.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_CHANGELOG = ROOT / "CHANGELOG.md"

# "## [2.1.0] - 2026-11-29" (brackets optional, date optional).
SECTION_RE = re.compile(r"^##\s+\[?([^\s\]]+)\]?(?:\s+-.*)?$")
NEXT_SECTION_RE = re.compile(r"^##\s")
LINK_DEF_RE = re.compile(r"^\s{0,3}\[[^\]]+\]:\s+\S+")
VERSION_RE = re.compile(r"^\d+\.\d+\.\d+(?:[-+][0-9A-Za-z.-]+)?$")


def normalize(version: str) -> str:
    """Strip an optional leading v/V so tags and bare versions both work."""
    value = version.strip()
    return value[1:] if value[:1] in ("v", "V") else value


def extract_section(text: str, version: str) -> list[str] | None:
    """Return the version's section lines, or None when it is absent."""
    lines = text.splitlines()
    for index, line in enumerate(lines):
        match = SECTION_RE.match(line)
        if not match or normalize(match.group(1)) != version:
            continue
        end = index + 1
        while end < len(lines) and not NEXT_SECTION_RE.match(lines[end]):
            end += 1
        section = lines[index:end]
        while section and not section[-1].strip():
            section.pop()
        # Link reference definitions (e.g. "[2.1.0]: https://...") are
        # bookkeeping for the changelog file, not release-note content.
        return [line for line in section if not LINK_DEF_RE.match(line)]
    return None


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("version", help="release version, e.g. 2.1.0 or v2.1.0")
    parser.add_argument(
        "--check",
        action="store_true",
        help="only verify that the section exists; do not print notes",
    )
    parser.add_argument(
        "--changelog",
        type=Path,
        default=DEFAULT_CHANGELOG,
        help=f"changelog file (default: {DEFAULT_CHANGELOG})",
    )
    args = parser.parse_args()

    version = normalize(args.version)
    if not VERSION_RE.match(version):
        print(
            f"error: invalid version '{args.version}' (expected x.y.z, optionally with a leading v)",
            file=sys.stderr,
        )
        return 2

    try:
        text = args.changelog.read_text(encoding="utf-8")
    except OSError as exc:
        print(f"error: cannot read {args.changelog}: {exc}", file=sys.stderr)
        return 1

    section = extract_section(text, version)
    if section is None:
        print(
            f"error: no CHANGELOG section for version {version} "
            f"(expected a '## [{version}]' heading in {args.changelog})",
            file=sys.stderr,
        )
        return 1

    if args.check:
        print(f"CHANGELOG.md has a section for {version}")
        return 0

    sys.stdout.write("\n".join(section) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
