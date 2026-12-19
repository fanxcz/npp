"""Workspace navigation and editor views for N++ Studio."""
from pathlib import Path
import subprocess
import sys
import tkinter as tk
from tkinter import ttk

from studio_ide import IdeFeatures
from studio_lab import lab


def pairs(source):
    """Match nested delimiters, skipping double quoted strings and comments."""
    import re
    stack = []
    matches = {}
    for token in re.finditer(r'//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\])*"|[(){}\[\]]', source):
        char = token.group()
        if char in '([{':
            stack.append((char, token.start()))
        elif char in ')]}' and stack and stack[-1][0] == '([{'[')]}'.index(char)]:
            _, start = stack.pop()
            matches[start] = token.start()
            matches[token.start()] = start
    return matches


class Workspace(IdeFeatures):
    def workspace_ui(self, menu, pane, sidebar, root, compiler):
        self.pane, self.sidebar = pane, sidebar
        self.sdk = root / 'native'
        self.locate = compiler
        target = tk.Menu(menu, tearoff=False)
        menu.add_cascade(label='Native SDK', menu=target)
        target.add_command(label='Open GPIO4 example', command=lambda: self.open_file(self.sdk / 'blink.npp'))
        target.add_command(label='Open portable heartbeat', command=lambda: self.open_file(self.sdk / 'heartbeat.npp'))
        target.add_command(label='Install verified RISC-V GCC', command=lambda: self.launch(
            [sys.executable, self.sdk / 'native.py', '--target', 'esp32c3', '--install']))
        target.add_command(label='Open SPI and UART example', command=lambda: self.open_file(self.sdk / 'buses.npp'))
        target.add_command(label='S3 Lab · inspect latest image', command=lambda: lab(self))
        target.add_command(label='Install verified Xtensa GCC', command=lambda: self.launch(
            [sys.executable, self.sdk / 'native.py', '--install']))
        target.add_command(label='Build RAM image', command=self.build_ram)
        target.add_command(label='SDK guide', command=lambda: self.open_file(self.sdk / 'README.md'))
        rail = ttk.Frame(pane, padding=(3, 8))
        pane.insert(0, rail, weight=0)
        for label, action in [('Files', self.toggle_sidebar), ('Find', self.project_search),
                              ('Git', lambda: self.launch(['git','status','-sb'], cwd=self.workspace)),
                              ('Split', self.split), ('Fold', self.fold), ('Map', self.minimap),
                              ('RAM', self.build_ram), ('Lab', lambda: lab(self)), ('Plot', self.open_plotter)]:
            ttk.Button(rail, text=label, width=5, style='Quiet.TButton',command=action).pack(fill='x', pady=2)
        self.bind('<Control-backslash>', lambda e: self.split())
        self.bind('<Control-b>', lambda e: self.toggle_sidebar())

    def build_ram(self):
        doc = self.doc()
        chip = self.chip.get()
        if chip not in ('esp32','esp32s2','esp32s3','esp32c3','esp32c6'):
            return self.log('Unsupported profile.')
        if not doc or not self.locate():
            return self.log('Open an N++ source and configure the compiler.')
        if (not doc.path or doc.dirty) and not self.save(doc):
            return
        if doc.path.suffix.lower() != '.npp':
            return self.log('Select a .npp source with fn run().')
        if chip != 'esp32s3':
            self.launch([sys.executable, self.sdk / 'native.py', '--compiler', self.locate(),
                         '--target', chip, '--out', doc.path.parent / 'build' / chip, doc.path])
            return
        image = doc.path.parent / 'build/s3/program.ram.bin'
        self.launch([sys.executable, self.sdk / 'native.py', '--compiler', self.locate(),
                     '--out', doc.path.parent / 'build' / 's3', doc.path],
                    done=lambda rc, _: lab(self, image) if not rc else None)

    def toggle_sidebar(self):
        if str(self.sidebar) in self.pane.panes():
            self.pane.forget(self.sidebar)
        else:
            self.pane.insert(1, self.sidebar, weight=0)

    def split(self):
        doc = self.doc()
        if not doc:
            return
        if getattr(doc, 'second', None):
            doc.second.destroy()
            doc.second = None
            doc.text.focus_set()
            return
        frame = doc.second = ttk.Frame(doc)
        frame.pack(side='right', fill='both', expand=True)
        peer = str(frame) + '.view'
        doc.text.peer_create(peer, wrap='none', font=self.codefont, width=35,
                             background=self.p['editor'], foreground=self.p['fg'],
                             insertbackground=self.p['fg'], padx=10, pady=10)
        scrollbar = ttk.Scrollbar(frame, command=lambda *a: self.tk.call(peer, 'yview', *a))
        scrollbar.pack(side='right', fill='y')
        self.tk.call(peer, 'configure', '-yscrollcommand', (str(scrollbar), 'set'))
        self.tk.call('pack', peer, '-fill', 'both', '-expand', 1)
        self.tk.call('bind', peer, '<<Modified>>', frame.register(doc.changed))

    def fold(self):
        doc = self.doc()
        if not doc:
            return
        t = doc.text
        if t.tag_ranges('fold'):
            t.tag_remove('fold', '1.0', 'end')
            return
        data = doc.content()
        pos = len(t.get('1.0','insert linestart'))
        start = data.find('{', pos, pos + len(t.get('insert linestart','insert lineend')))
        end = pairs(data).get(start)
        if end and '\n' in data[start:end]:
            t.tag_configure('fold', elide=True)
            t.tag_add('fold', f'1.0+{start+1}c', f'1.0+{end}c')
            t.mark_set('insert', f'1.0+{start}c')

    def minimap(self):
        doc = self.doc()
        if not doc:
            return
        if getattr(doc, 'map_view', None):
            doc.map_view.destroy()
            doc.map_view = None
            return
        canvas = doc.map_view = tk.Canvas(doc, width=74, highlightthickness=0)
        canvas.pack(side='right', fill='y')
        canvas.bind('<Button-1>', lambda e: doc.text.yview_moveto(e.y / max(1, canvas.winfo_height())))
        canvas.bind('<Configure>', lambda e: self.draw_map(doc))

    def draw_map(self, doc):
        canvas = getattr(doc, 'map_view', None)
        if not canvas:
            return
        lines = doc.content().splitlines()
        h = max(1, canvas.winfo_height())
        canvas.configure(bg=self.p['panel'])
        canvas.delete('all')
        for i in range(0, len(lines), max(1, len(lines)//h)):
            line = lines[i]
            y = i*h/len(lines)
            if line.strip():
                canvas.create_line(3+len(line)-len(line.lstrip()), y, min(72,3+len(line)), y,
                                   fill=self.p['accent'] if line.lstrip().startswith('fn ') else self.p['muted'])


def mark_pair(doc):
    t = doc.text
    t.tag_remove('brackets', '1.0', 'end')
    if int(t.index('end').split('.')[0]) > 8000:
        return
    nearby = t.get('insert-1c', 'insert+1c')
    if not any(c in '()[]{}' for c in nearby):
        return
    pos = len(t.get('1.0','insert'))
    match = pairs(doc.content())
    for i in (pos, pos-1):
        if i in match:
            t.tag_configure('brackets', background=doc.app.p['accent'])
            for k in (i, match[i]):
                t.tag_add('brackets', f'1.0+{k}c', f'1.0+{k+1}c')
            break
