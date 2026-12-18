"""Virtual Lab • ESP32-S3 behavioral model and desktop controls."""
import json
from pathlib import Path

PINS = (*range(1, 22), *range(35, 43), 45, 47, 48)
MODES = ('GPIO', 'Blink', 'ADC → GPIO 4')


class Board:
    def __init__(self):
        self.boot = False
        self.adc = 0
        self.reset()

    def reset(self):
        self.loader = self.boot
        self.mode = MODES[0]
        self.ms = 0
        self.high = set()
        self.events = []
        self.record(4)

    def record(self, pin):
        self.events.append(dict(us=self.ms * 1000, event='gpio_write', pin=pin,
                                value=int(pin in self.high)))
        if len(self.events) > 9999:
            del self.events[0]

    def write(self, pin, value):
        if self.loader or pin not in PINS:
            raise ValueError('GPIO unavailable')
        if (pin in self.high) != value:
            (self.high.add if value else self.high.discard)(pin)
            self.record(pin)

    def update(self):
        if not self.loader and self.mode != MODES[0]:
            self.write(4, self.ms % 1000 < 500 if self.mode == MODES[1] else self.adc >= 2048)

    def step(self):
        if self.ms < 3600000:
            self.ms += 50
            self.update()

    def export(self):
        rows = self.events + [dict(us=min(3600000, self.ms + 50) * 1000, event='end')]
        return ''.join(json.dumps(row, separators=(',', ':')) + '\n' for row in rows)


def main():
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk

    board = Board()
    root = tk.Tk()
    root.title('N++ Virtual Lab   /   ESP32-S3')
    root.configure(bg='#102332')
    dark, teal, ink = '#102332', '#69e4bc', '#e4eff7'
    picture = Path(__file__).with_name('s3.png')
    if picture.is_file():
        model = tk.PhotoImage(file=str(picture))
        board_view = tk.Label(root, image=model, bg=dark, borderwidth=0)
        board_view.pack(side='left', padx=8)
    body = tk.Frame(root, bg=dark, padx=22, pady=18)
    body.pack(fill='both', expand=True)
    running = tk.BooleanVar(value=True)
    boot = tk.BooleanVar()
    mode = tk.StringVar(value=MODES[0])
    status = tk.StringVar()
    adc = tk.IntVar()
    keys = {}

    def label(text):
        tk.Label(body, text=text, bg=dark, fg=ink, font=('Segoe UI', 12, 'bold')).pack(anchor='w', pady=5)

    def draw():
        state = 'ROM DOWNLOAD' if board.loader else 'RUN' if running.get() else 'PAUSE'
        status.set(f'{state}    {board.ms / 1000:.2f} s    GPIO 0 = {int(not board.boot)}    ADC = {board.adc}')
        for pin, key in keys.items():
            disabled = board.loader or (pin == 4 and board.mode != MODES[0])
            on = pin in board.high
            key.configure(bg=teal if on else '#254055', fg=dark if on else ink,
                          disabledforeground=dark if on else ink, state='disabled' if disabled else 'normal',
                          text=f'{pin:02}   {int(on)}')

    def reset():
        board.reset()
        mode.set(board.mode)
        draw()

    def settings(*_):
        board.boot = boot.get()
        board.adc = adc.get()
        board.mode = mode.get()
        board.update()
        draw()

    def toggle(pin):
        board.write(pin, pin not in board.high)
        draw()

    def save():
        path = filedialog.asksaveasfilename(defaultextension='.ndjson', initialfile='esp32s3.ndjson')
        if path:
            try:
                Path(path).write_text(board.export(), encoding='utf8')
            except OSError as exc:
                messagebox.showerror('Export', str(exc))

    def step():
        running.set(False)
        board.step()
        draw()

    def tick():
        if running.get():
            board.step()
            draw()
        root.after(50, tick)

    label('N++    /    ESP32-S3     •     DevKitC-1')
    tk.Label(body, textvariable=status, font=('Consolas', 11), bg=dark, fg=teal).pack(anchor='w', pady=8)
    bar = ttk.Frame(body)
    bar.pack(fill='x', pady=6)
    ttk.Checkbutton(bar, text='Hold BOOT', variable=boot, command=settings).pack(side='left')
    ttk.Button(bar, text='RESET', command=reset).pack(side='left')
    ttk.Checkbutton(bar, text='Run', variable=running, command=draw).pack(side='left')
    ttk.Button(bar, text='+50 ms', command=step).pack(side='left')
    ttk.Button(bar, text='Export NDJSON', command=save).pack(side='right')
    select = ttk.Combobox(body, values=MODES, textvariable=mode, state='readonly')
    select.pack(fill='x', pady=6)
    select.bind('<<ComboboxSelected>>', settings)
    label('ADC    /    0 – 4095')
    tk.Scale(body, from_=0, to=4095, variable=adc, orient='horizontal', command=settings,
             showvalue=False, highlightthickness=0, bg=dark, troughcolor='#254055').pack(fill='x')
    label('GPIO    /    pin · level')
    grid = tk.Frame(body, bg=dark)
    grid.pack(fill='both', expand=True)
    for i, pin in enumerate(PINS):
        key = tk.Button(grid, font=('Consolas', 11), width=7, relief='flat',
                        command=lambda p=pin: toggle(p))
        key.grid(row=i // 6, column=i % 6, padx=3, pady=3, sticky='nsew')
        grid.columnconfigure(i % 6, weight=1)
        keys[pin] = key
    label('BOOT + RESET   /   Release BOOT and RESET to resume')
    draw()
    root.after(50, tick)
    root.mainloop()


if __name__ == '__main__':
    main()
