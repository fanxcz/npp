"""Serial memory telemetry and a local, non-executing panel editor."""
import json
import tkinter as tk
from tkinter import ttk, filedialog, messagebox, simpledialog
from pathlib import Path
from studio_storage import snapshot, commit

POOLS = ('RAM', 'PSRAM', 'Flash')


def parse_memory(line):
    if not line.startswith('NPP_MEM ') or len(line) > 512:
        return None
    try:
        values = json.loads(line[8:])
        if not isinstance(values, dict) or set(values) != set(POOLS):
            return None
        for pair in values.values():
            if not isinstance(pair, list) or len(pair) != 2:
                return None
            if any(type(n) is not int for n in pair) or not 0 <= pair[0] <= pair[1] <= 2**32:
                return None
        return values
    except (ValueError, RecursionError):
        return None


def memory_window(app):
    window = tk.Toplevel(app)
    window.title('Memory · Serial')
    window.geometry('480x330')
    panel = ttk.Frame(window, padding=22)
    panel.pack(fill='both', expand=True)
    status = ttk.Label(panel, text='Connect serial and wait for NPP_MEM data')
    status.pack(anchor='w')
    rows = {}
    for pool in POOLS:
        name = ttk.Label(panel, text=pool)
        name.pack(anchor='w', pady=(18, 5))
        bar = ttk.Progressbar(panel, maximum=100)
        bar.pack(fill='x')
        rows[pool] = name, bar

    def refresh():
        from time import monotonic
        sample = getattr(app, 'memory_sample', None)
        if sample:
            port, stamp, data = sample
            age = int(monotonic() - stamp)
            status.config(text=f'{port}   ·   Last sample {age}s ago')
            for pool, (used, total) in data.items():
                label, bar = rows[pool]
                bar['value'] = 100 * used / total if total else 0
                label.config(text=(f'{pool}     {used/1024:,.1f} / {total/1024:,.1f} KiB'
                                   f'     {100*used/total:.1f}%' if total else pool+' · unavailable'))
        window.after(500, refresh)
    refresh()
    return window


def validate(items):
    if not isinstance(items, list) or len(items) > 64:
        raise ValueError('Expected up to 64 controls')
    for item in items:
        if not isinstance(item, dict) or set(item) != {'x','y','label'}:
            raise ValueError('Invalid control')
        if not isinstance(item['label'], str) or not 1 <= len(item['label']) <= 18:
            raise ValueError('Labels must contain 1–18 characters')
        for key, limit in [('x', 480), ('y', 336)]:
            if type(item[key]) is not int or not 0 <= item[key] <= limit:
                raise ValueError('Control outside canvas')
    return items


class Designer(tk.Toplevel):
    def __init__(self, app):
        super().__init__(app)
        self.title('Panel designer · 640 × 400')
        self.resizable(False, False)
        self.items, self.selected, self.dirty = [], None, False
        toolbar = ttk.Frame(self, padding=10)
        toolbar.pack(fill='x')
        for title, action in [('＋ Button', self.add), ('Rename', self.rename),
                              ('Delete', self.remove), ('Open', self.load), ('Save as…', self.export)]:
            ttk.Button(toolbar, text=title, command=action).pack(side='left', padx=3)
        self.canvas = tk.Canvas(self, width=640, height=400, bg='#101923', highlightthickness=0)
        self.canvas.pack()
        self.canvas.bind('<Button-1>', self.press)
        self.canvas.bind('<B1-Motion>', self.drag)
        self.protocol('WM_DELETE_WINDOW', lambda: self.discard() and self.destroy())
        self.draw()

    def discard(self):
        return not self.dirty or messagebox.askyesno('Panel', 'Discard unsaved layout?', parent=self, default='no')

    def draw(self):
        c = self.canvas
        c.delete('all')
        for x in range(8,640,16):
            for y in range(8,400,16):
                c.create_rectangle(x,y,x+1,y+1,outline='#233548',tags='grid')
        self.redraw_controls()

    def redraw_controls(self):
        c = self.canvas
        for i, item in enumerate(self.items):
            x, y = item['x'], item['y']
            c.create_rectangle(x+3,y+3,x+157,y+61,fill='#203648',
                               outline='#76dfc4' if i == self.selected else '#395168', width=2, tags='controls')
            c.create_text(x+80,y+32,text=item['label'],fill='#e9f4f9',width=146,tags='controls')

    def add(self):
        i = len(self.items)
        if i >= 64:
            return
        self.items.append(dict(x=(i%4)*160, y=(i//4%6)*64, label=f'Button {i+1}'))
        self.selected, self.dirty = i, True
        self.draw()

    def press(self, event):
        self.selected = None
        for i in reversed(range(len(self.items))):
            item = self.items[i]
            dx, dy = event.x-item['x'], event.y-item['y']
            if 0 <= dx < 160 and 0 <= dy < 64:
                self.selected, self.offset = i, (dx,dy)
                break
        self.draw()

    def drag(self, event):
        if self.selected is None:
            return
        item = self.items[self.selected]
        for key, value, offset, limit in zip(('x','y'), (event.x,event.y), self.offset, (480,336)):
            item[key] = max(0, min(limit, round((value-offset)/16)*16))
        self.dirty = True
        self.canvas.delete('controls')
        self.redraw_controls()

    def rename(self):
        if self.selected is None:
            return
        item = self.items[self.selected]
        label = simpledialog.askstring('Button', 'Label (1–18 characters)', initialvalue=item['label'], parent=self)
        if label and len(label) <= 18:
            item['label'], self.dirty = label, True
            self.draw()

    def remove(self):
        if self.selected is not None:
            self.items.pop(self.selected)
            self.selected, self.dirty = None, True
            self.draw()

    def load(self):
        path = filedialog.askopenfilename(parent=self, filetypes=[('Panel','*.json')])
        if path and self.discard():
            try:
                self.items = validate(json.loads(snapshot(Path(path)) or b''))
                self.selected, self.dirty = None, False
                self.draw()
            except (OSError, ValueError, RecursionError) as error:
                messagebox.showerror('Panel', str(error), parent=self)

    def export(self):
        path = filedialog.asksaveasfilename(parent=self, defaultextension='.json', filetypes=[('Panel','*.json')])
        if path:
            try:
                target = Path(path)
                commit(target, json.dumps(validate(self.items), indent=2, ensure_ascii=False), snapshot(target))
                self.dirty = False
            except (OSError, ValueError) as error:
                messagebox.showerror('Panel', str(error), parent=self)
