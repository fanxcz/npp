import io
import unittest

from studio_devices import parse_probe, board_description, usb_candidates
from studio_lsp import encode_message, read_message, utf16_length, offset_from_utf16


class IdeTests(unittest.TestCase):
    def test_supermini(self):
        info = parse_probe("Chip type: ESP32-S3 (QFN56) (revision v0.2)\nFeatures: Embedded Flash 4MB (XMC), Embedded PSRAM 2MB\nMAC: 12:34:56:78:9a:bc")
        self.assertEqual(info.chip, "esp32s3")
        self.assertEqual(info.flash, "4MB")
        self.assertEqual(info.psram, "2MB")
        self.assertIn("SuperMini-compatible", board_description(info))

    def test_unknown(self):
        for chip in ("ESP32-H2", "ESP32-P4", "ESP32-C5"):
            self.assertIsNone(parse_probe("Chip type: " + chip))

    def test_native_selection(self):
        self.assertEqual(usb_candidates([("COM1","Other",False),("COM5","Espressif",True)]),"COM5")
        self.assertEqual(usb_candidates([("COM1","Other",False)]),"")
        self.assertEqual(usb_candidates([("COM4","ESP",True),("COM5","ESP",True)]),"")

    def test_rpc(self):
        message = {"jsonrpc":"2.0","id":1,"result":"Привет 😀"}
        self.assertEqual(read_message(io.BytesIO(encode_message(message))),message)
        self.assertEqual(utf16_length("a😀b"),4)
        self.assertEqual(offset_from_utf16("a😀b",3),2)


if __name__ == "__main__":
    unittest.main()
