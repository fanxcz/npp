"""Read-only HTTPS registry client with an independently pinned index digest."""
import hashlib
import json
from pathlib import Path
import re
import tempfile
from urllib.parse import urlsplit, urljoin
from urllib.request import build_opener, HTTPRedirectHandler, ProxyHandler, Request

MAX_INDEX = 1024 * 1024
MAX_ARCHIVE = 32 * 1024 * 1024
DIGEST = re.compile(r"[a-f0-9]{64}\Z")
NAME = re.compile(r"[A-Za-z0-9_-]{1,64}\Z")
VERSION = re.compile(r"[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9.-]+)?\Z")


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        raise ValueError("registry redirects are forbidden")


def https_url(url):
    parsed = urlsplit(url)
    if (parsed.scheme != "https" or not parsed.hostname or parsed.username is not None
            or parsed.password is not None or parsed.fragment or parsed.query
            or "\\" in url or any(ord(c) < 33 for c in url)):
        raise ValueError("registry requires an HTTPS URL without credentials, query or fragment")
    return parsed


def fetch(url, limit, opener=None):
    https_url(url)
    client = opener or build_opener(ProxyHandler({}), NoRedirect())
    request = Request(url, headers={"Accept-Encoding": "identity", "User-Agent": "NppRegistry/1"})
    with client.open(request, timeout=15) as response:
        if response.geturl() != url or response.status != 200:
            raise ValueError("unexpected registry response")
        raw = response.read(limit + 1)
    if len(raw) > limit:
        raise ValueError("registry response exceeds size limit")
    return raw


def verified_index(url, expected, fetcher=fetch):
    https_url(url)
    if not isinstance(expected, str) or not DIGEST.fullmatch(expected):
        raise ValueError("provide a trusted index SHA-256")
    raw = fetcher(url, MAX_INDEX)
    if len(raw) > MAX_INDEX or hashlib.sha256(raw).hexdigest() != expected:
        raise ValueError("registry index SHA-256 mismatch")
    data = json.loads(raw)
    if not isinstance(data, dict) or data.get("schema") != 1 or not isinstance(data.get("packages"), list):
        raise ValueError("unsupported registry schema")
    seen = set()
    for entry in data["packages"]:
        if not isinstance(entry, dict):
            raise ValueError("invalid package record")
        name, version, digest, filename = (entry.get(k) for k in ("name", "version", "sha256", "file"))
        if not all(isinstance(v, str) for v in (name, version, digest, filename)):
            raise ValueError("invalid package record")
        if not NAME.fullmatch(name) or not VERSION.fullmatch(version) or not DIGEST.fullmatch(digest):
            raise ValueError("invalid package identity or digest")
        if not re.fullmatch(r"[A-Za-z0-9_-][A-Za-z0-9_.-]*\.nxpkg", filename):
            raise ValueError("registry archive must be a plain relative filename")
        key = (name.casefold(), version)
        if key in seen:
            raise ValueError("duplicate package identity")
        seen.add(key)
    return data


def search(url, expected, query="", fetcher=fetch):
    data = verified_index(url, expected, fetcher)
    return [p for p in data["packages"] if query.casefold() in p["name"].casefold()]


def get(url, expected, name, version, compiler, project, fetcher=fetch, installer=None):
    if not NAME.fullmatch(name) or not VERSION.fullmatch(version):
        raise ValueError("exact package name and version required")
    data = verified_index(url, expected, fetcher)
    matches = [p for p in data["packages"] if (p["name"], p["version"]) == (name, version)]
    if len(matches) != 1:
        raise ValueError("package not found")
    entry = matches[0]
    archive_url = urljoin(url, entry["file"])
    original, archive = https_url(url), https_url(archive_url)
    if (archive.hostname, archive.port) != (original.hostname, original.port):
        raise ValueError("archive must be on registry origin")
    raw = fetcher(archive_url, MAX_ARCHIVE)
    if len(raw) > MAX_ARCHIVE or hashlib.sha256(raw).hexdigest() != entry["sha256"]:
        raise ValueError("downloaded archive SHA-256 mismatch")
    if installer is None:
        from pkg_archive import install
        installer = install
    with tempfile.TemporaryDirectory(prefix="npp-registry-") as directory:
        path = Path(directory) / "package.nxpkg"
        path.write_bytes(raw)
        return installer(path, entry["sha256"], compiler, project, name, version)
