import hashlib
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import zipfile
from pkg_archive import inspect, install, catalog, select

MANIFEST = '[package]\nname = "demo"\nversion = "1.2.3"\n'


def archive(extra=None):
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w") as z:
        z.writestr("npp.toml", MANIFEST)
        z.writestr("src/main.npp", "fn demo() -> i64 { return 42 }\n")
        if extra is not None:
            z.writestr(*extra)
    return buffer.getvalue()


class PackageArchiveTest(unittest.TestCase):
    def test_identity(self):
        raw = archive()
        result = inspect(raw)
        self.assertEqual((result["name"], result["version"]), ("demo", "1.2.3"))
        self.assertEqual(result["sha256"], hashlib.sha256(raw).hexdigest())

    def test_unsafe(self):
        for name in ("../escape", "/absolute", "src/../escape", "src/CON.txt", "src/MAIN.NPP", "src//b", "src/trailing."):
            with self.subTest(name=name), self.assertRaises(ValueError):
                inspect(archive((name, "bad")))
        # zipfile would normalize these names on write. Preserve the raw bytes
        # in both ZIP headers so all hosts exercise the same reader behavior.
        raw = archive(("src/a-b", "bad"))
        for name in (b"src/a\\b", b"src/a\0b"):
            with self.subTest(name=name), self.assertRaises(ValueError):
                inspect(raw.replace(b"src/a-b", name))
        info = zipfile.ZipInfo("src/link")
        info.create_system = 3
        info.external_attr = 0o120777 << 16
        with self.assertRaises(ValueError):
            inspect(archive((info, "../outside")))

    def test_catalog_and_install(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            path = root / "demo-1.2.3.nxpkg"
            path.write_bytes(archive())
            index = root / "index.json"
            index.write_text(json.dumps(catalog(root)))
            file, digest = select(index, "demo", "1.2.3")
            self.assertTrue(file.samefile(path))
            project = root / "project"
            project.mkdir()
            (project / "npp.toml").write_text(MANIFEST)
            with patch("pkg_archive.shutil.which", return_value="/compiler"), patch("pkg_archive.subprocess.run") as run:
                with self.assertRaises(ValueError):
                    install(path, "0"*64, "npp", project)
                with self.assertRaises(ValueError):
                    install(path, digest, "npp", project, "other", "1.2.3")
                run.assert_not_called()
                def verify_call(args, **kwargs):
                    if args[2] == "add":
                        self.assertTrue((Path(args[3]) / "src/main.npp").is_file())
                run.side_effect = verify_call
                install(path, digest, "npp", project, "demo", "1.2.3")
                self.assertEqual(run.call_count, 2)
                self.assertEqual(run.call_args.args[0], ["/compiler", "pkg", "verify"])
            (root / "duplicate.nxpkg").write_bytes(archive())
            with self.assertRaises(ValueError):
                catalog(root)


if __name__ == "__main__":
    unittest.main()
