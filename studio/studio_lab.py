"""S3 RAM image inspection and explicit execution. Author: fanxcz."""
import hashlib
import struct
import sys
import tempfile
from pathlib import Path
import tkinter as tk
from tkinter import ttk, messagebox
from studio_devices import same_device, parse_probe

PADS = {
    4: 'External indicator / PWM',
    5: 'SPI clock',
    6: 'SPI data out',
    7: 'SPI chip select OR I²C clock',
    8: 'I²C data',
    19: 'USB D−  ·  reserved',
    20: 'USB D+  ·  reserved',
}


def inspect_image(data):
    if not 80 <= len(data) <= 65616 or data[:4] != bytes.fromhex('e9010220'):
        raise ValueError('Expected an N++ S3 RAM image')
    entry = struct.unpack_from('<I', data, 4)[0]
    base, size = struct.unpack_from('<II', data, 24)
    if data[12:14] != b'\x09\x00' or data[23] != 1 or base != 0x40380000:
        raise ValueError('Wrong chip, segment or digest flag')
    if not 0 < size <= 65536 or size % 4 or entry % 4 or not base <= entry < base + size:
        raise ValueError('Invalid entry or payload size')
    if len(data) != 64 + (size // 16 + 1)*16 or any(data[32+size:-33]):
        raise ValueError('Invalid padding or length')
    check = 0xef
    for byte in data[32:32+size]:
        check ^= byte
    if check != data[-33] or hashlib.sha256(data[:-32]).digest() != data[-32:]:
        raise ValueError('Damaged image')
    return size, entry


def execute(app, data):
    inspect_image(data)
    port, chip = app.port.get(), app.chip.get()
    info = app.chip_info
    def ready():
        return (port and app.port.get() == port and app.chip.get() == chip == 'esp32s3'
                and app.probed == (port, chip) and info and info.mac and not app.busy
                and not (app.serial_thread and app.serial_thread.is_alive()))
    if not ready():
        app.log('Disconnect the monitor and probe the S3 first.')
        return
    digest = hashlib.sha256(data).hexdigest()
    if not messagebox.askyesno('Run code on ESP32-S3?',
            f'{port}  ·  {info.mac}\nSHA256 {digest}\n\nThis resets the board and runs code in RAM. '
            'Code can change pins and persistent storage. Only run trusted builds with safe wiring. Continue?',
            parent=app, default='no'):
        return
    def verified(rc, output):
        if rc or not ready() or not same_device(info, parse_probe(output)):
            app.log('Device changed or probe failed. Cancelled.')
            return
        temp = tempfile.TemporaryDirectory()
        path = Path(temp.name) / 'verified.bin'
        path.write_bytes(data)
        app.invalidate_probe()
        app.launch([sys.executable, '-m', 'esptool', '--chip', chip, '--port', port,
                    '--no-stub', 'load-ram', path], done=lambda *_: temp.cleanup())
    if ready():
        app.launch([sys.executable, '-m', 'esptool', '--port', port, 'flash-id'], done=verified)


def lab(app, image=None):
    win = tk.Toplevel(app)
    win.title('N++   /   S3 Lab   ·   fanxcz')
    win.geometry('650x490')
    panel = ttk.Frame(win, padding=22)
    panel.pack(fill='both', expand=True)
    ttk.Label(panel, text='ESP32-S3   /   SuperMini', style='Brand.TLabel').pack(anchor='w')
    ttk.Label(panel, text='Target profile    •    Xtensa LX7    /    4 MiB Flash    /    2 MiB PSRAM').pack(anchor='w', pady=6)
    ttk.Label(panel, text='Signal guide   ·   Select a pad to inspect its role. No live signals.').pack(anchor='w', pady=8)
    row = ttk.Frame(panel)
    row.pack(fill='x')
    role = tk.StringVar(value=PADS[4])
    for pad, label in PADS.items():
        ttk.Button(row, text=f'IO{pad}', width=6, command=lambda s=label: role.set(s)).pack(side='left', padx=2)
    ttk.Label(panel, textvariable=role, style='Heading.TLabel').pack(anchor='w', pady=12)
    ttk.Separator(panel).pack(fill='x', pady=5)
    if image is None and app.chip.get() != 'esp32s3':
        ttk.Label(panel, text='Select ESP32-S3 for image inspection.').pack()
        return win
    if image is None:
        doc = app.doc()
        image = doc.path.parent / 'build/s3/program.ram.bin' if doc and doc.path else None
    if not image or not image.is_file():
        ttk.Label(panel, text='Build a RAM image with S3 to inspect its memory use.').pack(anchor='w')
        return win
    try:
        with image.open('rb') as f:
            data = f.read(65617)
        size, entry = inspect_image(data)
    except (ValueError, OSError) as exc:
        ttk.Label(panel, text=str(exc)).pack(anchor='w')
        return win
    ttk.Label(panel, text=f'IRAM    {size:,} / 65,536 bytes    ·    {size/65536:.2%}').pack(anchor='w', pady=8)
    ttk.Progressbar(panel, value=size, maximum=65536).pack(fill='x')
    ttk.Label(panel, text=f'Entry  0x{entry:08X}     /     BIN  {len(data):,} bytes     /     SHA-256 verified').pack(anchor='w', pady=9)
    ttk.Label(panel, text=str(image), wraplength=560).pack(anchor='w')
    ttk.Button(panel, text='Run this RAM image on probed S3…', command=lambda: execute(app, data)).pack(anchor='w', pady=16)
    return win
