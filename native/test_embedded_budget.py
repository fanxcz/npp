import struct
import tempfile
import unittest
from pathlib import Path
from embedded_debug import budget, inspect

def elf(flags=5, mem=64):
    ident=b"\x7fELF\x01\x01\x01"+bytes(9)
    hdr=struct.pack("<16sHHIIIIIHHHHHH",ident,2,94,1,0x40370000,52,0,0,52,32,1,0,0,0)
    ph=struct.pack("<IIIIIIII",1,84,0x40370000,0x40370000,16,mem,flags,4)
    return hdr+ph+bytes(16)

class Budget(unittest.TestCase):
    def test_limit_and_warning(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"app.elf";p.write_bytes(elf(7))
            r=budget(p,16,64)
            self.assertTrue(r["budget_pass"])
            self.assertEqual(r["zero_fill_bytes"],48)
            self.assertEqual(r["writable_segment_bytes"],64)
            self.assertTrue(r["warnings"])
            self.assertFalse(budget(p,15)["budget_pass"])
            with self.assertRaises(ValueError):budget(p,0)
    def test_malformed(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"app.elf";p.write_bytes(elf(mem=2))
            with self.assertRaises(ValueError):inspect(p)

if __name__=="__main__":unittest.main()
