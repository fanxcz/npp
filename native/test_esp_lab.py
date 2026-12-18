"""Cross-check desktop logic against the standalone web panel with a minimal DOM."""
import json
from pathlib import Path
import subprocess
import unittest

from esp_lab import Board, MODES


class LabTests(unittest.TestCase):
    def test_controls(self):
        board = Board()
        board.boot = True
        board.reset()
        board.boot = False
        with self.assertRaises(ValueError):
            board.write(4, True)
        board.reset()
        self.assertFalse(board.loader)
        for pin in (0, 22, 46, 49):
            with self.assertRaises(ValueError):
                board.write(pin, True)
        board.write(5, True)
        board.mode = MODES[1]
        board.update()
        for _ in range(10):
            board.step()
        self.assertEqual(board.high, {5})
        board.mode = MODES[2]
        board.adc = 2047
        board.update()
        self.assertNotIn(4, board.high)
        board.adc = 2048
        board.update()
        self.assertIn(4, board.high)
        board.step()
        board.write(5, False)
        panel = Path(__file__).with_name('esp_lab.html').read_text(encoding='utf8')
        code = panel.split('<script>')[1].split('virtualS3(document.getElementById')[0]
        driver = """
const assert=require('node:assert/strict');
const keys=[], widgets={};
const root={querySelector:s=>widgets[s]??={value:0,append:key=>keys.push(key)}};
const document={createElement:()=>({getAttribute(){},setAttribute(){}})};
const host={attachShadow:()=>root};
const setInterval=()=>{};
const trace=virtualS3(host,true);
assert.equal(keys.length,32);
widgets['#boot'].checked=true;
widgets['#reset'].onclick();
widgets['#boot'].checked=false;
assert(keys[3].disabled);
widgets['#reset'].onclick();
keys[4].onclick();
widgets.select.selectedIndex=1;widgets.select.onchange();
for(let i=0;i<10;i++)widgets['#step'].onclick();
widgets.select.selectedIndex=2;
const adc=widgets['[type=range]'];
adc.value=2047;adc.oninput();
adc.value=2048;adc.oninput();
widgets['#step'].onclick();keys[4].onclick();
process.stdout.write(trace());
"""
        result = subprocess.run(['node', '-'], input=code+driver, text=True,
                                capture_output=True, timeout=10)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, board.export())

    def test_trace_limit(self):
        board = Board()
        for i in range(10500):
            board.write(4, bool(i % 2))
            board.step()
        rows = [json.loads(row) for row in board.export().splitlines()]
        self.assertEqual(len(rows), 10000)
        self.assertEqual(rows[-1]['event'], 'end')
        self.assertTrue(all(a['us'] <= b['us'] for a,b in zip(rows, rows[1:])))


if __name__ == '__main__':
    unittest.main()
