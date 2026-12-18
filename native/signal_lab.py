"""Interactive inspection of trusted local firmware, with no board transport."""
import argparse
import json
from pathlib import Path
from simulator import simulate, simulate_hid


REPORT_NAMES = ('Release', 'Keyboard', 'Mouse', 'Gamepad', 'Media')


def valid_text(value, limit):
    return (isinstance(value, str) and value.strip() and len(value.encode('utf-16-le')) <= 2 * limit
            and all(ord(ch) >= 32 and ord(ch) != 127 for ch in value))


def panel_packets(path):
    """Only translate the panel envelope. HID semantics belong to controller.npp."""
    with Path(path).open('rb') as f:
        raw = f.read(4097)
    if len(raw) > 4096:
        raise ValueError('Panel exceeds 4096 bytes')
    try:
        panel = json.loads(raw.decode('utf-8'))
    except RecursionError as exc:
        raise ValueError('Too many nested JSON values') from exc
    if not isinstance(panel, dict) or not valid_text(panel.get('name'), 32):
        raise ValueError('Missing panel name')
    v2 = 'version' in panel
    if (set(panel) != ({'name', 'buttons', 'version'} if v2 else {'name', 'buttons'})
            or type(panel.get('version', 2)) is not int or panel.get('version', 2) != 2):
        raise ValueError('Expected Pult V1/V2')
    keys = panel['buttons']
    if not isinstance(keys, list) or not 1 <= len(keys) <= 12:
        raise ValueError('Select a panel with 1–12 buttons')
    result = []
    for key in keys:
        fields = {'label', 'mod', 'code'} | ({'type', 'wide'} if v2 else set())
        if (not isinstance(key, dict) or set(key) != fields or not valid_text(key['label'], 24)
                or type(key.get('wide', False)) is not bool
                or type(key['code']) is not int or type(key['mod']) is not int or not 0 <= key['mod'] <= 15):
            raise ValueError('Invalid button fields')
        if key.get('type', 'key') == 'key':
            if not 4 <= key['code'] <= 115:
                raise ValueError('Expected key usage 4–115')
            frame = bytes([6, 3, key['mod'], key['code'], 0, 0, 0, 0])
        elif key['type'] == 'media' and key['mod'] == 0:
            if key['code'] not in (111, 112, 181, 182, 183, 205, 226, 233, 234):
                raise ValueError('Unsupported media usage')
            frame = bytes([6, 6, key['code'], 0, 0, 0, 0, 0])
        else:
            raise ValueError('Unknown action or media modifier')
        result.append((key['label'], frame))
    return result


def trace_packets(path):
    """Read the chronological packet array exported by Pult Virtual S3."""
    with Path(path).open('rb') as stream:
        raw = stream.read(4097)
    if len(raw) > 4096:
        raise ValueError('Trace exceeds 4096 bytes')
    try:
        frames = json.loads(raw.decode('utf-8'))
    except RecursionError as exc:
        raise ValueError('Too many nested JSON values') from exc
    if not isinstance(frames, list) or not 1 <= len(frames) <= 64:
        raise ValueError('Expected 1–64 frames')
    result = []
    for index, value in enumerate(frames, 1):
        if (not isinstance(value, str) or len(value) != 16
                or any(c not in '0123456789abcdefABCDEF' for c in value)):
            raise ValueError(f'Invalid frame {index}: expected 16 hex digits')
        result.append((f'#{index}', bytes.fromhex(value)))
    return result


def probe(compiler, source, panel=None, *, trace=None):
    keys = trace_packets(trace) if trace is not None else panel_packets(panel)
    reports = simulate_hid(compiler, source, [frame for _, frame in keys])
    return [dict(report, label=label, frame=frame.hex(' '))
            for (label, frame), report in zip(keys, reports)]


def timeline(events):
    channels = {}
    for event in events:
        if event['event'] in ('gpio_read', 'gpio_write'):
            changes = channels.setdefault(event['pin'], [])
            if not changes or changes[-1][1] != event['value']:
                changes.append((event['us'], event['value']))
    return channels


def measure(steps, end):
    """Time high within the observed window; do not infer a pre-sample level."""
    span = end - steps[0][0]
    high = sum((steps[i + 1][0] if i + 1 < len(steps) else end) - start
               for i, (start, level) in enumerate(steps) if level)
    return high, 100 * high / span if span > 0 else None


def inspect_window(title, events, hid=False):
    import tkinter as tk
    from tkinter import ttk, filedialog
    root = tk.Tk()
    root.title('N++ · Signal Lab · ' + title)
    root.geometry('920x580')
    root.minsize(630, 400)
    tools = ttk.Frame(root, padding=10)
    tools.pack(fill='x')
    ttk.Label(tools, text='Virtual HID · no USB' if hid else 'GPIO · virtual time',
              font=('TkDefaultFont', 13, 'bold')).pack(side='left')

    def export():
        path = filedialog.asksaveasfilename(defaultextension='.json', filetypes=[('JSON', '*.json')])
        if path:
            Path(path).write_text(json.dumps(events, indent=2, ensure_ascii=False), encoding='utf-8')

    ttk.Button(tools, text='Export JSON…', command=export).pack(side='right')
    if not hid:
        canvas = tk.Canvas(root, bg='#101923', height=250, highlightthickness=0)
        scroll = ttk.Scrollbar(root, command=canvas.yview)
        canvas.configure(yscrollcommand=scroll.set)
        scroll.pack(side='right', fill='y')
        canvas.pack(fill='both', expand=True)
        channels = timeline(events)
        end = events[-1]['us'] if events else 0

        def draw(event):
            canvas.delete('all')
            width = max(event.width - 265, 1)
            height = 50 + 50 * len(channels)
            canvas.configure(scrollregion=(0, 0, event.width, height))
            for i in range(6):
                x = 70 + width * i / 5
                canvas.create_line(x, 35, x, height, fill='#283c4c')
                canvas.create_text(x, 18, text=f'{end*i/5000:g} ms', fill='#b3c5da')
            for row, (pin, steps) in enumerate(sorted(channels.items())):
                y = 70 + 50 * row
                canvas.create_text(35, y-12, text=f'IO {pin}', fill='#f1f5f9')
                duration, duty = measure(steps, end)
                summary = 'No interval' if duty is None else f'HIGH {duration/1000:g} ms · {duty:.1f}%'
                canvas.create_text(95+width, y-12, text=summary, anchor='w', fill='#78ebcb')
                for i, (start, high) in enumerate(steps):
                    stop = steps[i+1][0] if i+1 < len(steps) else end
                    left = 70 + width * start/max(end, 1)
                    right = 70 + width * stop/max(end, 1)
                    level = y - 25*high
                    canvas.create_line(left, level, max(left+1, right), level, fill='#78ebcb', width=2)
                    if i:
                        canvas.create_line(left, y, left, y-25, fill='#78ebcb', width=2)
        canvas.bind('<Configure>', draw)
    columns = ('Button', 'V6 packet', 'Status', 'Report', 'Payload', 'Pulse ms') if hid else ('µs', 'Event', 'Pin', 'Value')
    holder = ttk.Frame(root, padding=10)
    holder.pack(fill='both', expand=True)
    table = ttk.Treeview(holder, columns=columns, show='headings', height=9)
    bar = ttk.Scrollbar(holder, command=table.yview)
    bar.pack(side='right', fill='y')
    table.configure(yscrollcommand=bar.set)
    table.pack(fill='both', expand=True)
    for col in columns:
        table.heading(col, text=col)
        table.column(col, width=205 if col == 'V6 packet' else 120, minwidth=45)
    for e in events:
        if hid:
            name = REPORT_NAMES[e['report']] if e['emitted'] and e['report'] < len(REPORT_NAMES) else '—'
            values = (e['label'], e['frame'], e['status'], name, hex(e['payload']), e['pulse_ms'])
        else:
            values = (e['us'], e['event'], e['pin'], e['value'])
        table.insert('', 'end', values=values)
    if hid:
        accepted = sum(row['status'] == 200 and row['emitted'] for row in events)
        ttk.Label(tools, text=f'{accepted}/{len(events)} accepted', padding=8).pack(side='left')
    root.mainloop()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler')
    parser.add_argument('source', type=Path)
    inputs = parser.add_mutually_exclusive_group()
    inputs.add_argument('--panel', type=Path)
    inputs.add_argument('--trace', type=Path, help='Pult Virtual S3 packet JSON')
    parser.add_argument('--json', action='store_true')
    args = parser.parse_args()
    if args.panel or args.trace:
        events = probe(args.compiler, args.source, args.panel, trace=args.trace)
        status = int(any(e['status'] != 200 or not e['emitted'] for e in events))
    else:
        events, status = simulate(args.compiler, args.source)
    if args.json:
        print(json.dumps(events, ensure_ascii=False, indent=2))
    else:
        inspect_window(args.source.name, events, bool(args.panel or args.trace))
    return status


if __name__ == '__main__':
    raise SystemExit(main())
