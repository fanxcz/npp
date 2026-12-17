"""One child interpreter per local N++ debugging session."""
import os
import queue
import subprocess
import threading
import tkinter as tk
from tkinter import ttk, messagebox


class Debugger(tk.Toplevel):
    def __init__(self, app, compiler, path, source):
        super().__init__(app)
        self.title(f'Debug · {path.name}')
        self.geometry('880x540')
        self.compiler, self.path, self.source = compiler, path, source
        self.proc = None
        self.points = set()
        self.paused = False
        self.events = queue.Queue(512)
        head = ttk.Frame(self, padding=10)
        head.pack(fill='x')
        self.run_button = ttk.Button(head, text='Start', command=self.start)
        self.run_button.pack(side='left')
        self.actions = []
        for label, action in [('Step', 'step'), ('Continue', 'continue')]:
            button = ttk.Button(head, text=label, command=lambda a=action: self.resume(a))
            button.pack(side='left', padx=4)
            self.actions.append(button)
        ttk.Button(head, text='Stop', command=self.stop).pack(side='left')
        self.status = ttk.Label(head, text='Click a source line to toggle a breakpoint')
        self.status.pack(side='left', padx=12)
        body = ttk.Panedwindow(self, orient='horizontal')
        body.pack(fill='both', expand=True)
        self.code = tk.Text(body, width=54, bg='#101821', fg='#e1ecf3', wrap='none',
                            font=('Consolas', 12), padx=12, pady=10)
        body.add(self.code, weight=3)
        self.code.tag_configure('point', foreground='#ff968c', underline=True)
        self.code.tag_configure('active', background='#235c56')
        for n, line in enumerate(source.splitlines(), 1):
            self.code.insert('end', f'{n:4}   {line}\n')
        self.code.configure(state='disabled')
        self.code.bind('<Button-1>', self.toggle)
        side = ttk.Frame(body, padding=10)
        body.add(side, weight=2)
        ttk.Label(side, text='Local variables').pack(anchor='w')
        self.values = tk.Listbox(side, height=9)
        self.values.pack(fill='both', expand=True)
        ttk.Label(side, text='Output').pack(anchor='w', pady=(10,0))
        self.output = tk.Text(side, height=8, width=30, state='disabled')
        self.output.pack(fill='both', expand=True)
        self.pause(False)
        self.timer = self.after(40, self.poll)

    def toggle(self, event):
        if self.proc:
            return
        n = int(self.code.index(f'@{event.x},{event.y}').split('.')[0])
        if n > len(self.source.splitlines()):
            return
        self.points.symmetric_difference_update({n})
        change = self.code.tag_add if n in self.points else self.code.tag_remove
        change('point', f'{n}.0', f'{n}.end')
        self.status.config(text='Breakpoints · ' + ', '.join(map(str,sorted(self.points))))

    def pause(self, value):
        self.paused = value
        for button in self.actions:
            button.config(state='normal' if value else 'disabled')

    def start(self):
        if self.proc:
            return
        try:
            if self.path.read_text(encoding='utf-8-sig') != self.source:
                raise ValueError('File changed. Reopen the debugger.')
            env = dict(os.environ, NPP_STUDIO_DEBUG_FILE=self.path.resolve().as_posix(),
                       NPP_STUDIO_LINES=' '.join(map(str, self.points)))
            self.proc = subprocess.Popen([self.compiler,'run',str(self.path),'--interp=tree'],
                cwd=self.path.parent, env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, text=True, encoding='utf8', errors='replace')
        except (OSError, ValueError) as error:
            messagebox.showerror('Debug', str(error), parent=self)
            return
        self.run_button.config(state='disabled')
        self.status.config(text='Running')
        self.values.delete(0,'end')
        self.cancel = threading.Event()
        threading.Thread(target=self.read, args=(self.proc,self.cancel), daemon=True).start()

    def read(self, proc, cancel):
        with proc:
            while not cancel.is_set():
                line = proc.stdout.readline(4096)
                if not line:
                    break
                while not cancel.is_set():
                    try:
                        self.events.put(line.rstrip('\r\n'), timeout=.1)
                        break
                    except queue.Full:
                        continue
        if not cancel.is_set():
            self.events.put(proc.returncode)

    def resume(self, action):
        if not self.proc or not self.paused:
            return
        self.pause(False)
        self.status.config(text='Running')
        self.code.tag_remove('active','1.0','end')
        try:
            self.proc.stdin.write(action+'\n')
            self.proc.stdin.flush()
        except (OSError, ValueError):
            self.stop()

    def poll(self):
        for _ in range(100):
            try:
                line = self.events.get_nowait()
            except queue.Empty:
                break
            if isinstance(line,int):
                self.status.config(text=f'Finished · exit {line}')
                self.proc = None
                self.pause(False)
                self.run_button.config(state='normal')
                self.code.tag_remove('active','1.0','end')
            elif line.startswith('@NPP_STOP ') and line[10:].isascii() and line[10:].isdigit() and len(line)<19:
                n = int(line[10:])
                self.code.tag_add('active', f'{n}.0', f'{n}.end')
                self.code.see(f'{n}.0')
                self.status.config(text=f'Paused · line {n}')
                self.values.delete(0,'end')
            elif line.startswith('@NPP_VAR '):
                self.values.insert('end',line[9:])
            elif line == '@NPP_READY':
                self.pause(True)
            elif line:
                self.output.config(state='normal')
                self.output.insert('end',line+'\n')
                if int(self.output.index('end').split('.')[0]) > 500:
                    self.output.delete('1.0','50.0')
                self.output.see('end')
                self.output.config(state='disabled')
        self.timer = self.after(40,self.poll)

    def stop(self):
        if self.proc and self.proc.poll() is None:
            self.proc.kill()

    def destroy(self):
        self.after_cancel(self.timer)
        if self.proc:
            self.cancel.set()
        self.stop()
        super().destroy()
