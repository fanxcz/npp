"""Offline tests. Never opens a port."""
import sys
import unittest
from pathlib import Path
from unittest.mock import Mock, patch
from studio_lab import inspect_image, execute
from studio_devices import parse_probe

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'native'))
from native import ram_image, BASE


class LabTests(unittest.TestCase):
    def setUp(self):
        self.data = ram_image(bytes(256), BASE + 4)
        self.app = Mock(busy=False, serial_thread=None, probed=('COM3','esp32s3'))
        self.app.port.get.return_value = 'COM3'
        self.app.chip.get.return_value = 'esp32s3'
        self.probe = 'Chip type: ESP32-S3\nDetected flash size: 4MB\nMAC: 12:34:56:78:9a:bc'
        self.app.chip_info = parse_probe(self.probe)

    def test_digest(self):
        self.assertEqual(inspect_image(self.data), (256, BASE+4))
        for index in range(len(self.data)):
            damaged = bytearray(self.data)
            damaged[index] ^= 1
            with self.assertRaises(ValueError):
                inspect_image(damaged)

    @patch('studio_lab.messagebox.askyesno', return_value=False)
    def test_cancel(self, confirm):
        execute(self.app, self.data)
        self.app.launch.assert_not_called()
        confirm.assert_called_once()

    @patch('studio_lab.messagebox.askyesno', return_value=True)
    def test_swap(self, confirm):
        execute(self.app, self.data)
        self.app.launch.call_args.kwargs['done'](0, self.probe[:-1]+'d')
        self.assertEqual(self.app.launch.call_count, 1)

    @patch('studio_lab.messagebox.askyesno', return_value=True)
    def test_verified(self, confirm):
        execute(self.app, self.data)
        self.app.launch.call_args.kwargs['done'](0, self.probe)
        args = self.app.launch.call_args.args[0]
        self.assertEqual(args[-3:-1], ['--no-stub','load-ram'])
        self.assertEqual(args[-1].read_bytes(), self.data)
        self.app.launch.call_args.kwargs['done'](0, '')
        self.assertFalse(args[-1].exists())


if __name__ == '__main__':
    unittest.main()
