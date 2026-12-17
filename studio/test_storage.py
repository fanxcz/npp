import unittest
from unittest.mock import patch
import tempfile
from pathlib import Path
import studio_storage as store


class StorageTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.path = Path(folder.name) / 'Мой проект.npp'
        self.raw = b'\xef\xbb\xbfhello\r\n'
        self.path.write_bytes(self.raw)

    def test_roundtrip(self):
        self.assertEqual(store.decode(self.raw), 'hello\n')
        store.commit(self.path, 'new\n', self.raw)
        self.assertEqual(self.path.read_bytes(), self.raw.replace(b'hello', b'new'))

    def test_race(self):
        self.path.write_bytes(b'changed')
        with self.assertRaises(OSError):
            store.commit(self.path, 'lost', self.raw)
        self.assertEqual(self.path.read_bytes(), b'changed')

    def test_failure_cleanup(self):
        for op in ('fsync', 'replace'):
            with patch('os.' + op, side_effect=OSError), self.assertRaises(OSError):
                store.commit(self.path, 'lost', self.raw)
            self.assertEqual(self.path.read_bytes(), self.raw)
            self.assertEqual(list(self.path.parent.iterdir()), [self.path])

    def test_size(self):
        with self.assertRaises(ValueError):
            store.commit(self.path, 'Я' * 1000001, self.raw)
        self.assertEqual(self.path.read_bytes(), self.raw)

    def test_create(self):
        self.path.unlink()
        store.commit(self.path, 'тест', None)
        self.assertEqual(self.path.read_text(encoding='utf8'), 'тест')


if __name__ == '__main__':
    unittest.main()
