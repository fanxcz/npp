import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
from embedded import main, validate_flash_map


class EmbeddedCliTest(unittest.TestCase):
    def test_boards(self):
        main(["--compiler", "npp", "boards"])

    def test_ram_dispatch(self):
        with patch("embedded.build") as build:
            main(["--compiler", "npp", "build", "--board", "esp32c3", "--ram", "test.npp"])
            self.assertEqual(build.call_args.args[-1], "esp32c3")

    def test_flash_map(self):
        with tempfile.TemporaryDirectory() as directory:
            project = Path(directory)
            root = project / "build"
            root.mkdir()
            files = {"0x0": "boot.bin", "0x8000": "part.bin", "0x10000": "app.bin"}
            for name in files.values():
                (root / name).write_bytes(b"test")
            path = root / "flasher_args.json"
            data = {"extra_esptool_args": {"chip": "esp32s3"}, "flash_files": files}
            path.write_text(json.dumps(data))
            self.assertEqual([offset for offset, _ in validate_flash_map(project)], [0, 0x8000, 0x10000])
            data["extra_esptool_args"]["chip"] = "esp32c3"
            path.write_text(json.dumps(data))
            with self.assertRaises(ValueError):
                validate_flash_map(project)
            data["extra_esptool_args"]["chip"] = "esp32s3"
            files["0x400000"] = files.pop("0x10000")
            path.write_text(json.dumps(data))
            with self.assertRaises(ValueError):
                validate_flash_map(project)


if __name__ == "__main__":
    unittest.main()
