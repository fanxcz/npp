"""Run without a compiler. Exercise the trace reader and the HID adapter."""
import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from signal_lab import probe, trace_packets


class TraceTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.path = Path(directory.name) / 'trace.json'

    def test_order_and_duplicates(self):
        key = '0603005000000000'
        frames = [key, key, '0604000000000000']
        self.path.write_text(json.dumps(frames))
        with patch('signal_lab.simulate_hid', return_value=[{}] * 3) as run:
            reports = probe('npp', 'controller.npp', trace=self.path)
        run.assert_called_once_with('npp', 'controller.npp', list(map(bytes.fromhex, frames)))
        self.assertEqual([r['label'] for r in reports], ['#1', '#2', '#3'])

    def test_limits(self):
        for value in ([], {}, [0], ['ab'], ['zz' * 8], ['00' * 8] * 65, ['x' * 4097]):
            self.path.write_text(json.dumps(value))
            with self.assertRaises(ValueError):
                trace_packets(self.path)


if __name__ == '__main__':
    unittest.main()
