"""Capture actual desktop UI windows on a virtual display. No device or network."""
from pathlib import Path
import os
import sys
import time
from PIL import ImageGrab

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/"ui-screenshots"
OUT.mkdir(exist_ok=True)
sys.path[:0]=[str(ROOT/"studio"),str(ROOT/"native")]
from visual_builder import Builder
from sequence_editor import SequenceEditor
from graph_editor import GraphEditor
from package_manager_ui import PackageManager


def capture(app, filename, size, prepare=None):
    app.geometry(size+"+0+0")
    app.update_idletasks()
    app.update()
    if prepare:
        prepare(app)
    for _ in range(5):
        app.update()
        time.sleep(.05)
    x,y=app.winfo_rootx(),app.winfo_rooty()
    ImageGrab.grab(bbox=(x,y,x+app.winfo_width(),y+app.winfo_height())).save(OUT/filename)
    app.destroy()


capture(Builder(),"studio-gpio-builder.png","760x570")
capture(SequenceEditor(),"studio-sequence-editor.png","960x700")
capture(GraphEditor(),"studio-graph-editor.png","1140x760",lambda a:a.preview())
# This screenshot deliberately leaves the catalog empty, rather than inventing
# a connected registry or installed packages.
capture(PackageManager("npp",ROOT),"studio-package-manager.png","900x650")
print("Captured four actual Studio companion interfaces")
