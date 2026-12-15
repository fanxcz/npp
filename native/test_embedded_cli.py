import json
import struct
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
from embedded import main, validate_flash_map, flash, probe_identity, project_root
from embedded_debug import inspect, debug


class EmbeddedCliTest(unittest.TestCase):
    def test_pult_project_selection(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for relative in ("firmware/native", "firmware/npp-idf"):
                path = root / relative
                path.mkdir(parents=True)
                (path / "CMakeLists.txt").touch()
            self.assertEqual(project_root(root), root / "firmware/native")
            self.assertEqual(project_root(root / "firmware/npp-idf"), root / "firmware/npp-idf")

    def test_elf_inspection(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "firmware.elf"
            ident = bytes.fromhex("7f454c46010101") + bytes(9)
            header = struct.pack("<16sHHIIIIIHHHHHH", ident, 2, 94, 1, 0x40380000, 52, 0, 0, 52, 32, 1, 0, 0, 0)
            segment = struct.pack("<IIIIIIII", 1, 84, 0x40380000, 0x40380000, 4, 8, 5, 4)
            path.write_bytes(header + segment + b"test")
            report = inspect(path)
            self.assertEqual(report["architecture"], "xtensa")
            self.assertEqual(report["load_file_bytes"], 4)
            self.assertEqual(report["load_memory_bytes"], 8)
            self.assertEqual(report["segments"][0]["zero_fill_bytes"], 4)
            with patch("embedded_debug.shutil.which", return_value="gdb"), patch("embedded_debug.subprocess.run") as run:
                debug(path, batch=True)
                self.assertIn("info registers", run.call_args.args[0])
                self.assertIn("detach", run.call_args.args[0])
            path.write_bytes(header + segment)
            with self.assertRaises(ValueError):
                inspect(path)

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
