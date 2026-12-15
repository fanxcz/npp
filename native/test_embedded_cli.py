import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
from embedded import main, validate_flash_map, flash, probe_identity


class EmbeddedCliTest(unittest.TestCase):
    def test_boards(self):
        main(["--compiler", "npp", "boards"])

    def test_ram_dispatch(self):
        with patch("embedded.build") as build:
            main(["--compiler", "npp", "build", "--board", "esp32c3", "--ram", "test.npp"])
            self.assertEqual(build.call_args.args[-1], "esp32c3")

    def project(self, directory):
        project = Path(directory)
        root = project / "build"
        root.mkdir()
        (project / "CMakeLists.txt").touch()
        files = {"0x0": "boot.bin", "0x8000": "part.bin", "0x10000": "app.bin"}
        header = bytearray(24)
        header[0] = 0xe9
        header[3] = 0x20
        header[12] = 9
        for name in files.values():
            (root / name).write_bytes(header)
        path = root / "flasher_args.json"
        data = {"extra_esptool_args": {"chip": "esp32s3"}, "flash_files": files}
        path.write_text(json.dumps(data))
        return project, path, data

    def test_flash_map(self):
        with tempfile.TemporaryDirectory() as directory:
            project, path, data = self.project(directory)
            self.assertEqual([offset for offset, _ in validate_flash_map(project)], [0, 0x8000, 0x10000])
            data["extra_esptool_args"]["chip"] = "esp32c3"
            path.write_text(json.dumps(data))
            with self.assertRaises(ValueError):
                validate_flash_map(project)
            data["extra_esptool_args"]["chip"] = "esp32s3"
            data["flash_files"]["0x400000"] = data["flash_files"].pop("0x10000")
            path.write_text(json.dumps(data))
            with self.assertRaises(ValueError):
                validate_flash_map(project)

    def test_wrong_header(self):
        with tempfile.TemporaryDirectory() as directory:
            project, _, _ = self.project(directory)
            (project / "build/app.bin").write_bytes(b"bad")
            with self.assertRaises(ValueError):
                validate_flash_map(project)

    def test_flash_calls_write_after_verified_backup(self):
        with tempfile.TemporaryDirectory() as directory:
            project, _, _ = self.project(directory)
            info = "Detected flash size: 4MB\nMAC: 12:34:56:78:9a:bc"
            calls = []
            def run(command, **kwargs):
                calls.append(command)
                if "read-flash" in command:
                    Path(command[-1]).write_bytes(bytes(4194304))
            with patch("embedded.subprocess.check_output", return_value=info):
                with patch("embedded.subprocess.run", side_effect=run):
                    flash(project, "COM3", "12:34:56:78:9a:bc")
            self.assertEqual(sum("read-flash" in cmd for cmd in calls), 2)
            self.assertIn("write-flash", calls[-1])
            self.assertEqual(len(list((project / "backups").glob("*.bin.json"))), 1)

    def test_changed_device_blocks_write(self):
        with tempfile.TemporaryDirectory() as directory:
            project, _, _ = self.project(directory)
            info = "Detected flash size: 4MB\nMAC: 12:34:56:78:9a:bc"
            with patch("embedded.subprocess.check_output", return_value=info):
                with patch("embedded.subprocess.run") as run:
                    with self.assertRaises(ValueError):
                        flash(project, "COM3", "12:34:56:78:9a:bd")
                    run.assert_not_called()


if __name__ == "__main__":
    unittest.main()
