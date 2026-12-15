import hashlib
import json
import unittest
from unittest.mock import Mock
from pkg_registry import search, get, https_url, verified_index

URL = "https://packages.example.org/index.json"
RAW = b"example archive"
ENTRY = {"name":"demo","version":"1.0.0","file":"demo.nxpkg","sha256":hashlib.sha256(RAW).hexdigest()}


def index(entries):
    raw = json.dumps({"schema":1,"packages":entries}).encode()
    return raw, hashlib.sha256(raw).hexdigest()


class RegistryTest(unittest.TestCase):
    def test_search_and_get(self):
        raw, digest = index([ENTRY])
        def fetch(url, limit):
            return raw if url == URL else RAW
        self.assertEqual(search(URL,digest,"dem",fetch),[ENTRY])
        self.assertEqual(search(URL,digest,"missing",fetch),[])
        def install(path, expected, compiler, project, name, version):
            self.assertEqual(path.read_bytes(),RAW)
            self.assertEqual(expected,ENTRY["sha256"])
            self.assertEqual((name,version),("demo","1.0.0"))
            return "installed"
        self.assertEqual(get(URL,digest,"demo","1.0.0","npp",".",fetch,install),"installed")

    def test_bad_index(self):
        raw, digest = index([ENTRY])
        with self.assertRaises(ValueError):
            verified_index(URL,"0"*64,lambda *_:raw)
        for file in ("../demo.nxpkg","https://evil.example/demo.nxpkg","//evil.example/demo.nxpkg","a%2fb.nxpkg"):
            raw, digest = index([dict(ENTRY,file=file)])
            with self.assertRaises(ValueError):
                verified_index(URL,digest,lambda *_:raw)
        raw,digest=index([ENTRY,dict(ENTRY,name="DEMO")])
        with self.assertRaises(ValueError):
            verified_index(URL,digest,lambda *_:raw)

    def test_bad_archive(self):
        raw,digest=index([ENTRY])
        install=Mock()
        with self.assertRaises(ValueError):
            get(URL,digest,"demo","1.0.0","npp",".",lambda url,_:raw if url==URL else b"tampered",install)
        install.assert_not_called()

    def test_url(self):
        for url in ("http://example.org/index.json","https://a:b@example.org/index.json","https://example.org/i?secret=x","file:///tmp/index"):
            with self.assertRaises(ValueError):
                https_url(url)


if __name__ == "__main__":
    unittest.main()
