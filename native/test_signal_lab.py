"""GUI-independent GPIO timeline tests plus optional live Pult integration."""
from pathlib import Path
import sys
import json
import tempfile
from signal_lab import panel_packets, probe, timeline, measure
from simulator import simulate, simulate_hid

root = Path(__file__).resolve().parent
compiler = str(Path(sys.argv[1]).resolve())
events, status = simulate(compiler, root / 'simulate_demo.npp')
assert not status
assert timeline(events) == {4: [(0, 1), (100000, 0), (200000, 1), (300000, 0)]}
assert measure(timeline(events)[4], 400000) == (200000, 50.0)
assert measure([(100, 1), (101, 0)], 104) == (1, 25.0)
assert measure([(100, 1)], 100) == (0, None)
with tempfile.TemporaryDirectory() as folder:
    panel = Path(folder) / 'v1.json'
    panel.write_text('{"name":"Demo","buttons":[{"label":"A","code":4,"mod":0}]}')
    assert panel_packets(panel) == [('A', bytes.fromhex('0603000400000000'))]
    data = json.loads(panel.read_text())
    for field, value in (('code', 116), ('mod', 16), ('label', ' '), ('label', '😀' * 13)):
        panel.write_text(json.dumps(dict(data, buttons=[dict(data['buttons'][0], **{field: value})])))
        try:
            panel_packets(panel)
        except ValueError:
            pass
        else:
            raise AssertionError('Invalid button accepted')
    for value in ('{}', 'null', '[]', ' ' * 4097, '{"name":"A","buttons":[],"version":3}'):
        panel.write_text(value)
        try:
            panel_packets(panel)
        except ValueError:
            pass
        else:
            raise AssertionError('Malformed panel accepted')
print('PASS: timeline and panel input')
if len(sys.argv) > 2:
    pult = Path(sys.argv[2])
    controller = pult / 'firmware/native/main/controller.npp'
    reports = probe(compiler, controller, pult / 'panels/studio.json')
    assert [r['payload'] for r in reports] == [0x160001, 0x90001, 205, 234, 233]
    assert [r['report'] for r in reports] == [1, 1, 4, 4, 4]
    assert all(r['emitted'] and r['pulse_ms'] == 12 and r['status'] == 200 for r in reports)
    results = simulate_hid(compiler, controller, [bytes.fromhex(f) for f in (
        '060100817f000000', '0602ff0000000100', '0604000000000000', '0606ff0000000000')])
    assert [r['report'] for r in results] == [2, 3, 0, 0]
    assert results[-1]['status'] == 400 and not results[-1]['emitted']
    print('PASS: Pult keyboard, media, mouse, gamepad, release and invalid input')
