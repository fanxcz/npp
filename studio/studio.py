"""N++ Studio 1.0 Preview — native Tk editor and ESP-IDF development frontend."""
from __future__ import annotations
import studio_insights as insights
import studio_storage as storage
import glob
import os
import queue
import re
import subprocess
import sys
import threading
from pathlib import Path
import tkinter as tk
from tkinter import ttk, filedialog, messagebox, simpledialog, font as tkfont

from studio_workspace import Workspace, mark_pair
from studio_devices import parse_probe, board_description, usb_candidates, flash_bytes, same_device, verified_backup

ROOT = Path(__file__).resolve().parent
# Work both from a source checkout (studio/studio.py) and a portable ZIP.
if not (ROOT / 'examples' / 'esp32').is_dir() and (ROOT.parent / 'examples' / 'esp32').is_dir():
    ROOT = ROOT.parent
CHIPS = ('esp32s3', 'esp32s2', 'esp32c3', 'esp32c6', 'esp32')
SAMPLE = 'fn main() {\n    print("Hello from N++ Studio")\n}\n'
KEYWORDS = set('fn let mut const return if else while for in break continue import extern struct enum match true false bool string i64 u64 i32 u32 f64 f32 void as print'.split())
TOKEN = re.compile(r'//[^\n]*|#[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\\n])*"|\b(?:0x[0-9a-fA-F]+|\d+(?:\.\d+)?)\b|\b[A-Za-z_][A-Za-z_0-9]*\b')
# The Windows archive includes the pure-Python pyserial dependency.
if (ROOT / "vendor").is_dir():
    sys.path.insert(0, str(ROOT / "vendor"))

PALETTES = {
    'Dark': dict(bg='#17191e', panel='#20232a', surface='#2b3039', editor='#15181d',
                 fg='#e4e6ec', muted='#a1a8b7', border='#343945', accent='#9dbaff',
                 action='#375eaf', selected='#304369', comment='#91a591', keyword='#c4adfa',
                 string='#c5d999', number='#f1c891', line='#1d2531', error='#f2a4a4', success='#9dbaff'),
    'Light': dict(bg='#f3f4f6', panel='#ebedf1', surface='#e3e7ed', editor='#ffffff',
                  fg='#202632', muted='#505e73', border='#cdd3df', accent='#2853ab',
                  action='#335bb4', selected='#d6e4ff', comment='#387853', keyword='#7040ad',
                  string='#246c29', number='#9d5808', line='#f1f5ff', error='#a4373b', success='#335bb4'),
}

def find_compiler():
    import shutil
    configured = os.environ.get('NPP_COMPILER')
    if configured and Path(configured).is_file(): return configured
    bundled = ROOT / 'bin' / ('npp.exe' if os.name == 'nt' else 'npp')
    if bundled.is_file():
        return str(bundled)
    for folder in ('build', 'build/Release', 'build/RelWithDebInfo', 'build/Debug'):
        built = ROOT / folder / bundled.name
        if built.is_file():
            return str(built)
    return shutil.which('npp')

def detect_chip(text):
    info = parse_probe(text)
    return info.chip if info else None

def list_ports():
    try:
        from serial.tools import list_ports as serial_ports
        return [(p.device, p.description, p.vid == 0x303A) for p in serial_ports.comports()]
    except ImportError:
        if os.name == 'nt':
            import winreg
            result = []
            try:
                with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r'HARDWARE\DEVICEMAP\SERIALCOMM') as key:
                    for i in range(winreg.QueryInfoKey(key)[1]):
                        name, value, _ = winreg.EnumValue(key, i)
                        result.append((value, name, False))
            except OSError: pass
            return result
        return [(p, 'Serial port', False) for p in sorted(set(glob.glob('/dev/ttyACM*') + glob.glob('/dev/ttyUSB*') + glob.glob('/dev/cu.*')))]

class Document(ttk.Frame):
    def __init__(self, app, path=None, content=''):
        super().__init__(app.tabs)
        self.app, self.path, self.saved = app, path, content
        self.pending = None
        self.gutter = tk.Canvas(self, width=54, highlightthickness=0, takefocus=0)
        self.gutter.pack(side='left', fill='y')
        frame = ttk.Frame(self); frame.pack(side='left', expand=True, fill='both')
        self.text = tk.Text(frame, undo=True, maxundo=100, autoseparators=True, wrap='none', font=app.codefont,
                            relief='flat', highlightthickness=0, borderwidth=0, padx=10, pady=10, tabs=(app.codefont.measure('    '),), insertwidth=2)
        sy = ttk.Scrollbar(frame, orient='vertical', command=self.scroll); sx = ttk.Scrollbar(frame, orient='horizontal', command=self.text.xview)
        self.text.configure(yscrollcommand=lambda a,b: (sy.set(a,b), self.draw_gutter()), xscrollcommand=sx.set)
        sy.pack(side='right', fill='y'); sx.pack(side='bottom', fill='x'); self.text.pack(expand=True, fill='both')
        self.text.insert('1.0', content); self.text.edit_reset(); self.text.edit_modified(False)
        self.text.bind('<<Modified>>', self.changed); self.text.bind('<Configure>', lambda e: self.draw_gutter())
        self.text.bind('<KeyRelease>', lambda e: (app.update_status(), mark_pair(self), self.mark_current_line())); self.text.bind('<ButtonRelease-1>', lambda e: (app.update_status(), mark_pair(self), self.mark_current_line()))
        self.text.bind('<Tab>', self.indent); self.text.bind('<Return>', self.newline)
        self.apply_theme(); self.highlight(); self.after_idle(self.draw_gutter)
    def content(self): return self.text.get('1.0','end-1c')
    @property
    def dirty(self): return self.content() != self.saved
    def scroll(self,*args): self.text.yview(*args); self.draw_gutter()
    def indent(self, _): self.text.insert('insert','    '); return 'break'
    def newline(self, _):
        line=self.text.get('insert linestart','insert'); indent=re.match(r'[ \t]*',line).group()
        self.text.insert('insert','\n'+indent+('    ' if line.rstrip().endswith(('{',':')) else '')); return 'break'
    def changed(self, _=None):
        if not self.text.edit_modified(): return
        self.text.edit_modified(False); self.app.update_status(); self.draw_gutter()
        if self.pending: self.after_cancel(self.pending)
        self.pending=self.after(180,self.highlight)
    def apply_theme(self):
        p=self.app.p
        self.text.configure(bg=p['editor'],fg=p['fg'],insertbackground=p['fg'],selectbackground=p['selected'],selectforeground=p['fg'])
        self.gutter.configure(bg=p['panel'])
        for tag in ('comment','keyword','string','number'): self.text.tag_configure(tag,foreground=p[tag])
        self.text.tag_configure('match',background=p['selected']); self.text.tag_configure('current_line',background=p['line']); self.mark_current_line(); self.draw_gutter()
    def mark_current_line(self):
        self.text.tag_remove('current_line','1.0','end')
        self.text.tag_add('current_line','insert linestart','insert lineend+1c')
        self.text.tag_lower('current_line')
        self.draw_gutter()
    def draw_gutter(self):
        if not self.winfo_exists(): return
        self.gutter.delete('all'); line=int(self.text.index('@0,0').split('.')[0]); last=int(self.text.index('end-1c').split('.')[0]); p=self.app.p; active=int(self.text.index('insert').split('.')[0])
        while line<=last:
            info=self.text.dlineinfo(f'{line}.0')
            if info is None: break
            self.gutter.create_text(43,info[1],anchor='ne',text=str(line),font=self.app.codefont,fill=p['accent'] if line==active else p['muted']); line+=1
    def destroy(self):
        if self.pending:
            self.after_cancel(self.pending); self.pending=None
        super().destroy()
    def highlight(self):
        self.pending=None
        self.app.draw_map(self)
        for tag in ('comment','keyword','string','number'): self.text.tag_remove(tag,'1.0','end')
        source=self.content()
        if len(source)>500_000: return
        for m in TOKEN.finditer(source):
            word=m.group(); tag=None
            if word.startswith(('//','/*','#')): tag='comment'
            elif word.startswith('"'): tag='string'
            elif word[0].isdigit(): tag='number'
            elif word in KEYWORDS: tag='keyword'
            if tag: self.text.tag_add(tag,f'1.0+{m.start()}c',f'1.0+{m.end()}c')

class Studio(Workspace, tk.Tk):
    def __init__(self):
        super().__init__(); self.title('N++ Studio 1.0 Preview   ·   fanxcz'); self.geometry(f'{min(1340,self.winfo_screenwidth())}x{min(840,self.winfo_screenheight()-70)}'); self.minsize(780,540)
        self.theme='Dark'; self.p=PALETTES[self.theme]; self.style=ttk.Style(self); self.style.theme_use('clam')
        families=set(tkfont.families(self)); ui=next((x for x in ('Segoe UI','Inter','DejaVu Sans','Arial') if x in families),'TkDefaultFont')
        code=next((x for x in ('Cascadia Mono','Consolas','DejaVu Sans Mono','Courier New') if x in families),'TkFixedFont')
        self.uifont=tkfont.Font(family=ui,size=10); self.codefont=tkfont.Font(family=code,size=12)
        self.option_add('*Font', self.uifont); self.events=queue.Queue(); self.proc=None; self.busy=False; self.probed=None; self.serial_stop=threading.Event(); self.serial_thread=None; self.serial_writes=queue.Queue(maxsize=32); self.chip_info=None; self.port_identity=None
        self.port=tk.StringVar(); self.chip=tk.StringVar(value='esp32s3'); self.baud=tk.StringVar(value='115200'); self.search=tk.StringVar(); self.status=tk.StringVar(value='Ready'); self.board_status=tk.StringVar(value='No device probed'); self.workspace=ROOT
        self.task_status=tk.StringVar(value='Ready'); self.compiler_status=tk.StringVar(value='Compiler ready' if find_compiler() else 'Compiler not found')
        self.workspace_status=tk.StringVar(value=str(self.workspace.name)); self.file_count=tk.StringVar(value='')
        self.port.trace_add('write',lambda *_: self.invalidate_probe()); self.chip.trace_add('write',lambda *_: self.invalidate_probe())
        self.make_ui(); self.apply_theme(); self.init_ide(find_compiler); self.restore_session(); self.refresh_files(); self.scan_ports(); self.drain_timer=self.after(80,self.drain); self.scan_timer=self.after(2500,self.periodic_scan); self.protocol('WM_DELETE_WINDOW',self.quit_studio)
        self.log('N++ Studio 1.0 Preview · compiler: '+str(find_compiler() or 'not found'))
    def make_ui(self):
        menu=tk.Menu(self); self.config(menu=menu)
        file=tk.Menu(menu,tearoff=False); menu.add_cascade(label='File',menu=file)
        for label,cmd,key in [('New',self.new,'Ctrl+N'),('Open…',self.open_file,'Ctrl+O'),('Open folder…',self.open_folder,''),('Save',self.save,'Ctrl+S'),('Save as…',lambda:self.save(save_as=True),''),('Close tab',self.close_tab,'Ctrl+W'),('Exit',self.quit_studio,'')]: file.add_command(label=label,command=cmd,accelerator=key)
        view=tk.Menu(menu,tearoff=False); menu.add_cascade(label='View',menu=view); view.add_command(label='Switch light / dark',command=self.switch_theme); view.add_command(label='Increase editor font',command=lambda:self.zoom(1)); view.add_command(label='Decrease editor font',command=lambda:self.zoom(-1))
        self.ide_menu(menu)
        package_menu=tk.Menu(menu,tearoff=False); menu.add_cascade(label="Packages",menu=package_menu)
        package_menu.add_command(label="Package Manager…",command=self.package_manager)
        tools = tk.Menu(menu, tearoff=False)
        menu.add_cascade(label='Tools', menu=tools)
        tools.add_command(label='Debug N++ file…', command=self.debug_file)
        tools.add_command(label='Memory monitor', command=lambda: insights.memory_window(self))
        tools.add_command(label='Panel designer', command=lambda: insights.Designer(self))
        tools.add_command(label='Benchmark current N++ file…', command=self.benchmark)
        embedded_menu=tk.Menu(menu,tearoff=False); menu.add_cascade(label="Embedded",menu=embedded_menu)
        embedded_menu.add_command(label="Firmware graph editor…",command=lambda:self.launch([sys.executable,ROOT/"native/graph_editor.py"]))
        embedded_menu.add_command(label="Firmware sequence designer…",command=lambda:self.launch([sys.executable,ROOT/"native/sequence_editor.py"]))
        embedded_menu.add_command(label="Visual GPIO builder…",command=lambda:self.launch([sys.executable,ROOT/"native/visual_builder.py"]))
        embedded_menu.add_command(label="Supported boards",command=lambda:self.embedded_project("boards"))
        embedded_menu.add_command(label="Simulate current N++ file",command=lambda:self.embedded_project("simulate"))
        embedded_menu.add_command(label="GPIO signal viewer…", command=lambda:self.embedded_project("gpio"))
        embedded_menu.add_command(label="Pult · virtual HID monitor…", command=lambda:self.embedded_project("hid"))
        embedded_menu.add_command(label="Inspect ELF memory segments…",command=lambda:self.embedded_project("inspect"))
        embedded_menu.add_command(label="Visual ELF memory report…",command=self.elf_memory_report)
        embedded_menu.add_command(label="Read debug registers via OpenOCD…",command=lambda:self.embedded_project("debug"))
        embedded_menu.add_command(label="Build Pult / IDF project…",command=lambda:self.embedded_project("build"))
        embedded_menu.add_command(label="Flash S3 project with backup…",command=lambda:self.embedded_project("flash"))
        embedded_menu.add_command(label="Open USB HID example",command=lambda:self.open_file(ROOT/"examples/esp32-usb/main/main.npp"))
        header=ttk.Frame(self,padding=(12,6),style='Panel.TFrame'); header.pack(fill='x')
        mark=tk.Canvas(header,width=30,height=28,bg='#365fbc',highlightthickness=0)
        mark.pack(side='left',padx=(0,8))
        mark.create_line(6,21,6,7,17,21,17,7,fill='white',width=3)
        mark.create_line(20,10,28,10,fill='white',width=2)
        mark.create_line(24,6,24,14,fill='white',width=2)
        ttk.Label(header,text='N++ Studio',style='Brand.TLabel').pack(side='left',padx=(0,12))
        ttk.Label(header,textvariable=self.workspace_status,style='PanelMuted.TLabel').pack(side='left')
        ttk.Button(header,text='Theme',command=self.switch_theme,style='Quiet.TButton').pack(side='right')
        ttk.Label(header,textvariable=self.compiler_status,style='PanelMuted.TLabel').pack(side='right',padx=(0,14))
        tools=ttk.Frame(self,padding=(12,7)); tools.pack(fill='x')
        for label,cmd in [('New',self.new),('Open',self.open_file),('Save',self.save),('Format',lambda:self.desktop('fmt'))]:
            ttk.Button(tools,width=-4,text=label,command=cmd,style='Quiet.TButton').pack(side='left',padx=2)
        ttk.Separator(tools,orient='vertical').pack(side='left',fill='y',padx=8)
        for label,cmd in [('Check',lambda:self.desktop('check')),('Build',lambda:self.desktop('build'))]:
            ttk.Button(tools,width=-4,text=label,command=cmd).pack(side='left',padx=2)
        ttk.Button(tools,width=-4,text='Run   F5',command=lambda:self.desktop('run'),style='Primary.TButton').pack(side='left',padx=3)
        ttk.Button(tools,width=-4,text='Stop',command=self.stop_process).pack(side='left',padx=2)
        ttk.Button(tools,width=-4,text='Debug',command=self.debug_file).pack(side='right',padx=2)
        pane=ttk.Panedwindow(self,orient='horizontal'); pane.pack(fill='both',expand=True,padx=10,pady=(0,5))
        sidebar=ttk.Frame(pane,padding=6,width=286,style='Panel.TFrame'); main=ttk.Panedwindow(pane,orient='vertical'); pane.add(sidebar,weight=0); pane.add(main,weight=1)
        self.workspace_ui(menu,pane,sidebar,ROOT,find_compiler)
        self.side_tabs=ttk.Notebook(sidebar); self.side_tabs.pack(fill='both',expand=True)
        project=ttk.Frame(self.side_tabs,padding=10,style='Panel.TFrame')
        device_page=ttk.Frame(self.side_tabs,style='Panel.TFrame')
        self.side_tabs.add(project,text='Project'); self.side_tabs.add(device_page,text='Device')
        self.device_canvas=tk.Canvas(device_page,highlightthickness=0,width=255)
        device_scroll=ttk.Scrollbar(device_page,orient='vertical',command=self.device_canvas.yview)
        self.device_canvas.configure(yscrollcommand=device_scroll.set)
        device_scroll.pack(side='right',fill='y'); self.device_canvas.pack(side='left',fill='both',expand=True)
        device=ttk.Frame(self.device_canvas,padding=10,style='Panel.TFrame')
        device_id=self.device_canvas.create_window(0,0,anchor='nw',window=device)
        device.bind('<Configure>',lambda _:self.device_canvas.configure(scrollregion=self.device_canvas.bbox('all')))
        self.device_canvas.bind('<Configure>',lambda event:self.device_canvas.itemconfigure(device_id,width=event.width))
        ttk.Label(project,text='EXPLORER',style='Section.TLabel').pack(anchor='w')
        ttk.Button(project,text='Open folder…',command=self.open_folder).pack(fill='x',pady=(8,6))
        ttk.Label(project,textvariable=self.file_count,style='PanelMuted.TLabel').pack(anchor='w',pady=(0,6))
        file_area=ttk.Frame(project,style='Panel.TFrame'); file_area.pack(fill='both',expand=True)
        self.tree=ttk.Treeview(file_area,show='tree',height=10); self.tree.pack(side='left',fill='both',expand=True)
        scroll=ttk.Scrollbar(file_area,orient='vertical',command=self.tree.yview); scroll.pack(side='right',fill='y'); self.tree.configure(yscrollcommand=scroll.set)
        self.tree.bind('<Double-1>',self.tree_open)
        ttk.Label(device,text='ESP32 DEVICE',style='Section.TLabel').pack(anchor='w')
        ttk.Label(device,textvariable=self.board_status,wraplength=242,style='PanelMuted.TLabel').pack(fill='x',pady=(8,14))
        ttk.Label(device,text='Serial port',style='Panel.TLabel').pack(anchor='w'); self.ports=ttk.Combobox(device,textvariable=self.port,state='readonly'); self.ports.pack(fill='x',pady=(3,8))
        ttk.Label(device,text='Target chip',style='Panel.TLabel').pack(anchor='w'); ttk.Combobox(device,textvariable=self.chip,values=CHIPS,state='readonly').pack(fill='x',pady=(3,8))
        row=ttk.Frame(device,style='Panel.TFrame'); row.pack(fill='x'); ttk.Button(row,text='Refresh',command=self.scan_ports).pack(side='left',fill='x',expand=True); ttk.Button(row,text='Probe',command=self.probe,style='Primary.TButton').pack(side='left',fill='x',expand=True,padx=(5,0))
        ttk.Separator(device).pack(fill='x',pady=12)
        for label,cmd in [('Open blink.npp',lambda:self.open_file(ROOT/'examples/esp32/main/blink.npp')),('Build IDF firmware',lambda:self.embedded(False)),('Flash with backup…',lambda:self.embedded(True)),('Install serial tools',self.install_tools)]: ttk.Button(device,text=label,command=cmd).pack(fill='x',pady=(4,0))
        ttk.Label(device,text='Serial monitor baud',style='Panel.TLabel').pack(anchor='w',pady=(12,0)); ttk.Combobox(device,textvariable=self.baud,values=('9600','57600','115200','230400','460800'),state='readonly').pack(fill='x')
        row=ttk.Frame(device,style='Panel.TFrame'); row.pack(fill='x',pady=6); ttk.Button(row,text='Connect',command=self.serial_connect).pack(side='left',fill='x',expand=True); ttk.Button(row,text='Disconnect',command=self.serial_disconnect).pack(side='left',fill='x',expand=True,padx=(5,0))
        editor_area=ttk.Frame(main); main.add(editor_area,weight=4)
        self.crumbs=ttk.Label(editor_area, padding=(12,4), style='Heading.TLabel')
        self.crumbs.pack(fill='x')
        findbar=ttk.Frame(editor_area,padding=(8,5)); findbar.pack(fill='x'); ttk.Label(findbar,text='Find').pack(side='left'); entry=ttk.Entry(findbar,textvariable=self.search,width=14); entry.pack(side='left',padx=6,expand=True,fill='x'); entry.bind('<Return>',lambda e:self.find()); ttk.Button(findbar,width=-4,text='Next',command=self.find).pack(side='left'); ttk.Button(findbar,width=-4,text='Close tab',command=self.close_tab).pack(side='right')
        self.tabs=ttk.Notebook(editor_area); self.tabs.pack(expand=True,fill='both'); self.tabs.bind('<<NotebookTabChanged>>',lambda e:self.update_status())
        bottom=ttk.Frame(main,padding=5); main.add(bottom,weight=1)
        self.bottom_tabs=ttk.Notebook(bottom); self.bottom_tabs.pack(fill='both',expand=True)
        console=ttk.Frame(self.bottom_tabs); self.bottom_tabs.add(console,text='Output / Serial')
        bar=ttk.Frame(console); bar.pack(fill='x')
        ttk.Button(bar,text='Clear',command=self.clear_log).pack(side='right')
        self.command=tk.StringVar()
        prompt=ttk.Frame(console,padding=(6,4))
        prompt.pack(side='bottom',fill='x')
        ttk.Label(prompt,text='Workspace  ›').pack(side='left',padx=5)
        self.command_entry=ttk.Entry(prompt,textvariable=self.command,font=self.codefont)
        self.command_entry.pack(side='left',fill='x',expand=True)
        self.command_entry.bind('<Return>',self.run_command)
        self.bind('<Control-grave>',self.focus_command)
        ttk.Button(prompt,text='Execute',command=self.run_command).pack(side='right',padx=4)
        self.output=tk.Text(console,height=7,wrap='word',state='disabled',font=self.codefont,highlightthickness=0,relief='flat',padx=8,pady=8)
        self.output.pack(side='left',fill='both',expand=True)
        out_scroll=ttk.Scrollbar(console,orient='vertical',command=self.output.yview); out_scroll.pack(side='right',fill='y'); self.output.configure(yscrollcommand=out_scroll.set)
        self.problems=ttk.Treeview(self.bottom_tabs,columns=('file','line','code','message'),show='headings',height=6)
        for col,width in [('file',130),('line',55),('code',95),('message',480)]:
            self.problems.heading(col,text=col.title()); self.problems.column(col,width=width)
        self.bottom_tabs.add(self.problems,text='Problems (0)')
        self.problem_locations={}
        self.problems.bind('<Double-1>',lambda e:self.navigate(self.problem_locations.get(self.problems.focus())))
        footer=ttk.Frame(self,style='Panel.TFrame',padding=(12,6)); footer.pack(fill='x')
        self.task_label=ttk.Label(footer,textvariable=self.task_status,style='Task.TLabel'); self.task_label.pack(side='left',padx=(0,15))
        ttk.Label(footer,textvariable=self.status,style='PanelMuted.TLabel').pack(side='right')
        for key,cmd in [('n',self.new),('o',self.open_file),('s',self.save),('w',self.close_tab),('f',entry.focus_set)]: self.bind(f'<Control-{key}>',lambda e,fn=cmd:(fn(),'break')[1])
        self.bind('<Control-plus>',lambda e:self.zoom(1)); self.bind('<Control-minus>',lambda e:self.zoom(-1)); self.bind('<F5>',lambda e:self.desktop('run'))
    def apply_theme(self):
        p=self.p; self.configure(bg=p['bg']); s=self.style
        s.configure('.',font=self.uifont,background=p['bg'],foreground=p['fg'],fieldbackground=p['editor'],bordercolor=p['border'],lightcolor=p['border'],darkcolor=p['border'],troughcolor=p['panel'])
        family=self.uifont.actual('family')
        s.configure('TFrame',background=p['bg'])
        s.configure('Panel.TFrame',background=p['panel'])
        s.configure('Panel.TLabel',background=p['panel'],foreground=p['fg'])
        s.configure('PanelMuted.TLabel',background=p['panel'],foreground=p['muted'])
        s.configure('Section.TLabel',background=p['panel'],foreground=p['accent'],font=(family,10,'bold'))
        s.configure('Task.TLabel',background=p['panel'],foreground=p['accent'],font=(family,10,'bold'))
        s.configure('Brand.TLabel',background=p['panel'],font=(family,13,'bold'),foreground=p['fg'])
        s.configure('Heading.TLabel',font=(family,10,'bold'),foreground=p['muted'])
        s.configure('TButton',background=p['surface'],foreground=p['fg'],padding=(8,5),borderwidth=0)
        s.map('TButton',background=[('pressed',p['selected']),('active',p['selected'])])
        s.configure('Quiet.TButton',background=p['bg'],borderwidth=0,padding=(9,6))
        s.map('Quiet.TButton',background=[('pressed',p['selected']),('active',p['surface'])])
        s.configure('Primary.TButton',background=p['action'],foreground='#ffffff',padding=(13,6),borderwidth=0)
        s.map('Primary.TButton',background=[('pressed',p['action']),('active',p['action'])],foreground=[('active','#ffffff')])
        s.configure('TNotebook',background=p['panel'],borderwidth=0,tabmargins=(0,0,0,0))
        s.configure('TNotebook.Tab',padding=(11,6),background=p['surface'],foreground=p['muted'])
        s.map('TNotebook.Tab',background=[('selected',p['editor'])],foreground=[('selected',p['fg'])])
        s.configure('Treeview',background=p['editor'],fieldbackground=p['editor'],foreground=p['fg'],rowheight=24,borderwidth=0)
        s.configure('Treeview.Heading',background=p['panel'],foreground=p['muted'],font=(family,10,'bold'))
        s.map('Treeview',background=[('selected',p['selected'])],foreground=[('selected',p['fg'])])
        s.map('TCombobox',fieldbackground=[('readonly',p['editor'])],foreground=[('readonly',p['fg'])])
        s.configure('TProgressbar',background=p['action'],troughcolor=p['surface'],bordercolor=p['border'])
        s.configure('TEntry',fieldbackground=p['editor'],foreground=p['fg'],insertcolor=p['fg'],padding=4)
        s.configure('TScrollbar',background=p['surface'],arrowsize=12)
        self.output.configure(bg=p['editor'],fg=p['fg'],selectbackground=p['selected'])
        self.device_canvas.configure(bg=p['panel'])
        for tag,color in [('command',p['accent']),('error',p['error']),('success',p['success'])]:
            self.output.tag_configure(tag,foreground=color)
        for d in self.documents(): d.apply_theme()
    def switch_theme(self): self.theme='Light' if self.theme=='Dark' else 'Dark'; self.p=PALETTES[self.theme]; self.apply_theme()
    def zoom(self, delta): self.codefont.configure(size=max(9,min(24,self.codefont.cget('size')+delta))); [d.draw_gutter() for d in self.documents()]
    def documents(self): return [self.nametowidget(t) for t in self.tabs.tabs()]
    def doc(self): return self.nametowidget(self.tabs.select()) if self.tabs.select() else None
    def new(self,content=''):
        d=Document(self,content=content); self.tabs.add(d,text='Untitled.npp'); self.tabs.select(d); d.text.focus_set(); self.update_status(); return d
    def open_file(self,path=None):
        path=path or filedialog.askopenfilename(filetypes=[('Source / text','*.npp *.py *.c *.cpp *.h *.hpp *.txt *.md *.json *.toml *.yaml *.yml'),('All files','*')]);
        if not path: return
        try:
            path=Path(path).resolve()
            for d in self.documents():
                if d.path==path: self.tabs.select(d); return
            if path.stat().st_size>2_000_000: raise ValueError('File exceeds 2 MB editor limit.')
            raw = storage.snapshot(path)
            d = Document(self, path, storage.decode(raw))
            d.disk = raw
            self.tabs.add(d,text=path.name); self.tabs.select(d); d.text.focus_set(); self.update_status()
        except (OSError,UnicodeError,ValueError) as e: messagebox.showerror('Open file',str(e),parent=self)
    def save(self,doc=None,save_as=False):
        d=doc or self.doc()
        if d is None: return False
        path=d.path
        if path is None or save_as:
            chosen=filedialog.asksaveasfilename(defaultextension='.npp',initialfile=path.name if path else 'main.npp',filetypes=[('N++','*.npp'),('All files','*')]);
            if not chosen: return False
            path=Path(chosen).resolve()
        try:
            if any(other is not d and other.path == path for other in self.documents()):
                raise ValueError('This file is open in another tab.')
            current = storage.snapshot(path)
            if path == d.path:
                if current != getattr(d, 'disk', None):
                    if not messagebox.askyesno(
                        'External changes', 'The file changed or was deleted outside Studio. '
                        'Overwrite it with this tab? Choose No to cancel and use Save As.',
                        default='no', parent=self):
                        return False
                elif not d.dirty:
                    return True
            content = d.content()
            d.disk = storage.commit(path, content, current)
            d.path, d.saved = path, content
            self.update_status()
            self.refresh_files()
            return True
        except (OSError, ValueError) as error:
            messagebox.showerror('Save failed', str(error), parent=self)
            return False
    def confirm_close(self,d):
        if not d.dirty:return True
        ans=messagebox.askyesnocancel('Unsaved changes','Save changes before closing?',parent=self)
        return False if ans is None else self.save(d) if ans else True
    def close_tab(self):
        d=self.doc()
        if d and self.confirm_close(d): self.tabs.forget(d); d.destroy(); self.update_status()
    def destroy(self):
        if hasattr(self,'lsp'): self.close_ide()
        for timer in (getattr(self,"drain_timer",None),getattr(self,"scan_timer",None)):
            if timer: self.after_cancel(timer)
        super().destroy()
    def quit_studio(self):
        if not all(self.confirm_close(d) for d in self.documents()): return
        self.store_session(); self.serial_disconnect(); self.stop_process(); self.destroy()
    def update_status(self):
        for d in self.documents(): self.tabs.tab(d,text=(d.path.name if d.path else 'Untitled.npp')+(' •' if d.dirty else ''))
        d=self.doc()
        self.crumbs.configure(text='  ›  '.join(d.path.parts[-4:]) if d and d.path else 'Untitled')
        if d:
            row,col=d.text.index('insert').split('.'); self.status.set(f'{d.path.name if d.path else "Untitled.npp"}   |   Ln {row}, Col {int(col)+1}   |   UTF-8   |   {len(d.content())} characters')
        else: self.status.set('Ready')
    def open_folder(self):
        path=filedialog.askdirectory(initialdir=self.workspace)
        if path:self.workspace=Path(path);self.refresh_files();self.restart_lsp()
    def refresh_files(self):
        self.tree.delete(*self.tree.get_children()); self.file_nodes={}; count=0
        self.workspace_status.set(self.workspace.name or str(self.workspace))
        folders={Path('.'): ''}
        for base,dirs,files in os.walk(self.workspace):
            dirs[:]=sorted(d for d in dirs if not d.startswith('.') and d not in {'build','dist','__pycache__','bin','lib','share','third-party','include','node_modules'})
            for file in sorted(files):
                p=Path(base)/file
                if p.suffix.lower() not in {'.npp','.py','.c','.cpp','.h','.hpp','.md','.txt','.json','.toml','.html','.css','.js','.rs','.asm','.ino','.yaml','.yml'}:continue
                relative=p.relative_to(self.workspace)
                parent=Path('.')
                for component in relative.parts[:-1]:
                    child=parent/component
                    if child not in folders:
                        folders[child]=self.tree.insert(folders[parent],'end',text=component,open=len(child.parts)<2)
                    parent=child
                node=self.tree.insert(folders[parent],'end',text=p.name); self.file_nodes[node]=p; count+=1
                if count>=350:
                    self.file_count.set('350 files shown · limit reached'); return
        self.file_count.set(f'{count} files')
    def tree_open(self,_):
        path=self.file_nodes.get(self.tree.focus());
        if path:self.open_file(path)
    def find(self):
        d=self.doc(); q=self.search.get()
        if not d or not q:return
        d.text.tag_remove('match','1.0','end'); at=d.text.search(q,'insert+1c',stopindex='end',nocase=True) or d.text.search(q,'1.0',stopindex='end',nocase=True)
        if at: d.text.tag_add('match',at,f'{at}+{len(q)}c'); d.text.mark_set('insert',at); d.text.see(at); d.text.focus_set()
        else:self.log('Not found: '+q)
    def log(self,line):
        self.output.configure(state='normal'); text=str(line).rstrip('\n');
        tag='command' if text.startswith('> ') else 'error' if re.search(r'\b(error|failed|fatal)\b',text,re.I) else 'success' if text.startswith('Finished · exit code 0') else ''
        self.output.insert('end',text+'\n',tag);
        if int(self.output.index('end-1c').split('.')[0])>5000:self.output.delete('1.0','1000.0')
        self.output.see('end-1c'); self.output.configure(state='disabled')
    def clear_log(self):self.output.configure(state='normal');self.output.delete('1.0','end');self.output.configure(state='disabled')
    def package_manager(self):
        compiler=find_compiler()
        if not compiler:
            messagebox.showerror("N++ compiler","Compiler not found",parent=self)
            return
        self.launch([sys.executable,ROOT/"native/package_manager_ui.py","--compiler",str(compiler),"--project",str(self.workspace)])
    def debug_file(self):
        from studio_debug import Debugger
        doc = self.doc()
        compiler = find_compiler()
        if not doc or not compiler or self.busy:
            self.log('Open a document and select the local N++ debug compiler first.')
            return
        if self.save(doc) and doc.path.suffix.lower() == '.npp':
            Debugger(self, str(Path(compiler).resolve()), doc.path, doc.content())

    def benchmark(self):
        doc = self.doc()
        compiler = find_compiler()
        if not compiler or not doc or self.busy:
            self.log('A compiler, an open document and an idle task queue are required.')
            return
        if not self.save(doc) or doc.path.suffix.lower() != '.npp':
            return
        runs = simpledialog.askinteger('Benchmark', f'Run {doc.path.name} repeatedly. Only run trusted code.\nNumber of runs:',
                                       minvalue=1, maxvalue=100, initialvalue=5, parent=self)
        if runs:
            self.launch([compiler, 'bench', doc.path, '--runs', str(runs)], cwd=doc.path.parent)

    def focus_command(self,event=None):
        self.bottom_tabs.select(0)
        self.command_entry.focus_set()
        return 'break'

    def run_command(self,event=None):
        # Only run an explicitly submitted command. Never restore commands from projects.
        line=self.command.get().strip()
        if line and not self.busy:
            shell=[os.environ.get('COMSPEC','cmd.exe'),'/d','/c'] if os.name=='nt' else ['/bin/sh','-c']
            self.command.set('')
            self.launch([*shell,line],cwd=self.workspace)
        return 'break'

    def launch(self,args,cwd=None,done=None,env=None):
        if self.busy: self.log('Another task is running. Stop it first.');return
        self.bottom_tabs.select(0)
        self.busy=True; self.task_status.set('Running task…'); self.log('> '+subprocess.list2cmdline([str(a) for a in args]))
        def worker():
            output=[]; rc=127
            try:
                self.proc=subprocess.Popen([str(a) for a in args],cwd=cwd or ROOT,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,encoding='utf-8',errors='replace',bufsize=1,stdin=subprocess.DEVNULL)
                for line in self.proc.stdout:
                    if done: output.append(line)
                    self.events.put(('log',line))
                rc=self.proc.wait()
            except OSError as e:self.events.put(('log',str(e)))
            finally:self.proc=None; self.events.put(('done',(rc,''.join(output),done)))
        threading.Thread(target=worker,daemon=True).start()
    def drain(self):
        for _ in range(250):
            try: kind,data=self.events.get_nowait()
            except queue.Empty:break
            if kind=='log':self.log(data)
            elif kind=='serial':
                import time
                port, line = data
                sample = insights.parse_memory(line)
                if sample is not None:
                    self.memory_sample = (port, time.monotonic(), sample)
                else:
                    self.log(line)
                    self.serial_value(line)
            elif kind in ('lsp','lsp_error'):self.lsp_event(kind,data)
            elif kind=='done':
                rc,out,fn=data;self.busy=False;self.task_status.set('Task succeeded' if rc==0 else f'Task failed · {rc}');self.log(f'Finished · exit code {rc}')
                if fn:fn(rc,out)
        self.drain_timer=self.after(80,self.drain)
    def stop_process(self):
        p=self.proc
        if p and p.poll() is None:p.terminate()
    def desktop(self,action):
        d=self.doc()
        if not d or not self.save(d):return
        if d.path.suffix.lower()=='.py':
            if action=='run':self.launch([sys.executable,d.path],cwd=d.path.parent)
            elif action=='check':self.launch([sys.executable,'-m','py_compile',d.path],cwd=d.path.parent)
            else:self.log('Python supports Check and Run here.')
            return
        suffix=d.path.suffix.lower()
        checks={'.c':['cc','-fsyntax-only'],'.cpp':['c++','-fsyntax-only'],
                '.js':['node','--check'],'.rs':['rustc','--emit=metadata','-o',os.devnull],
                '.s':['as','-o',os.devnull]}
        if suffix in checks and action=='check':
            self.launch(checks[suffix]+[d.path],cwd=d.path.parent)
            return
        compiler=find_compiler()
        if not compiler:self.log('N++ compiler not found. Set NPP_COMPILER.');return
        if d.path.suffix.lower()!='.npp':self.log('Select a .npp source file for this operation.');return
        def done(rc,_):
            if action=='fmt' and rc==0 and not d.dirty:
                try:
                    if not d.winfo_exists():return
                    raw = storage.snapshot(d.path)
                    text = storage.decode(raw)
                    d.disk = raw
                    d.text.delete('1.0','end');d.text.insert('1.0',text);d.saved=text;self.update_status()
                except (OSError, ValueError, tk.TclError) as error: self.log(str(error))
        self.launch([compiler,action,d.path],cwd=d.path.parent,done=done)
    def invalidate_probe(self):self.probed=None;self.chip_info=None;self.board_status.set('Probe required')
    def scan_ports(self):
        try:ports=list_ports()
        except OSError as e:self.log(str(e));return
        values=[p[0] for p in ports];self.ports.configure(values=values)
        if self.port.get() not in values:
            chosen=usb_candidates(ports)
            if self.port.get()!=chosen:self.port.set(chosen)
        if not values:self.board_status.set('No serial devices found')
        elif self.probed is None:
            candidate=usb_candidates(ports)
            self.board_status.set(f'Espressif USB · {candidate} · click Probe' if candidate else f'{len(values)} serial port(s) found. Select and Probe.')
    def periodic_scan(self):
        if not self.busy and not (self.serial_thread and self.serial_thread.is_alive()):self.scan_ports()
        self.scan_timer=self.after(2500,self.periodic_scan)
    def install_tools(self):self.launch([sys.executable,'-m','pip','install','pyserial==3.5','esptool>=5,<6'],done=lambda rc,_:self.scan_ports() if rc==0 else None)
    def probe(self):
        port=self.port.get()
        if not port:self.log('Choose a serial port first.');return
        if self.serial_thread and self.serial_thread.is_alive():self.log('Disconnect the monitor first.');return
        def done(rc,out):
            info=parse_probe(out) if rc==0 else None
            if info and self.port.get()==port:
                self.chip.set(info.chip);self.probed=(port,info.chip);self.chip_info=info;self.board_status.set(f'{port} · {board_description(info)}')
            else:self.board_status.set('Probe failed. Enter BOOT / RESET; verify esptool installed.')
        self.launch([sys.executable,'-m','esptool','--port',port,'flash-id'],done=done)
    def elf_memory_report(self):
        elf=filedialog.askopenfilename(initialdir=self.workspace,parent=self,filetypes=[("ELF files","*.elf"),("All files","*")])
        if not elf:return
        try:
            import importlib.util
            spec=importlib.util.spec_from_file_location("npp_embedded_debug",ROOT/"native"/"embedded_debug.py")
            if spec is None or spec.loader is None:raise ValueError("Embedded SDK missing")
            module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
            report=module.inspect(elf)
        except (OSError,ValueError,ImportError) as error:
            messagebox.showerror("ELF report",str(error),parent=self);return
        window=tk.Toplevel(self);window.title("Embedded ELF · static memory report");window.geometry("640x480")
        panel=ttk.Frame(window,padding=16);panel.pack(fill="both",expand=True)
        ttk.Label(panel,text=report["architecture"]+" · entry "+report["entry"],font=("TkDefaultFont",14,"bold")).pack(anchor="w")
        total=max(1,report["load_memory_bytes"])
        for label,key in [("File-backed load bytes","load_file_bytes"),("Mapped segment bytes","load_memory_bytes"),
                          ("Executable segments","executable_segment_bytes"),("Writable segments","writable_segment_bytes"),("Zero-fill","zero_fill_bytes")]:
            value=report[key]
            ttk.Label(panel,text=f"{label}  ·  {value:,} B").pack(anchor="w",pady=(9,1))
            ttk.Progressbar(panel,maximum=total,value=min(value,total)).pack(fill="x")
        ttk.Label(panel,text="Static ELF segments; not measured heap or exact Flash usage.\n"+("; ".join(report["warnings"])),wraplength=570).pack(anchor="w",pady=12)

    def embedded_project(self, action):
        compiler=find_compiler()
        if not compiler:
            self.log("N++ compiler not found.")
            return
        if action=="boards":
            self.launch([compiler,"embedded","boards"])
            return
        if action in ("gpio", "hid"):
            doc = self.doc()
            if not doc or not self.save(doc) or not doc.path or doc.path.suffix.lower() != ".npp":
                self.log("Open a trusted controller.npp or GPIO program first.")
                return
            args = [sys.executable, ROOT/"native/signal_lab.py", compiler, doc.path]
            if action == "hid":
                panel = filedialog.askopenfilename(parent=self, title="Pult V1/V2 panel",
                                                   filetypes=[("Pult JSON", "*.json")])
                if not panel:return
                args.extend(["--panel", panel])
            if messagebox.askokcancel("Local simulation", f"Compile and execute {doc.path.name} on this computer? "
                                      "Only run trusted sources. No board required.", parent=self):
                self.launch(args)
            return
        if action=="simulate":
            doc=self.doc()
            if not doc or not self.save(doc) or not doc.path or doc.path.suffix.lower()!=".npp":return
            self.launch([compiler,"embedded","simulate","--source",doc.path])
            return
        if action in ("inspect","debug"):
            elf=filedialog.askopenfilename(initialdir=self.workspace,parent=self,filetypes=[("ELF files","*.elf"),("All files","*")])
            if not elf:return
            args=[compiler,"embedded",action,"--elf",elf]
            if action=="debug":
                if not messagebox.askyesno("Debug MCU?","Start OpenOCD yourself first. Attaching may halt the MCU. Continue?",parent=self,default="no"):return
                args.extend(["--batch","--confirm"])
            self.launch(args)
            return
        chosen=filedialog.askdirectory(initialdir=self.workspace,parent=self)
        if not chosen:return
        project=Path(chosen)
        if action=="build":
            if self.chip.get()!="esp32s3":
                self.log("The embedded project CLI currently supports S3 IDF builds only.")
                return
            self.launch([compiler,"embedded","build","--board","esp32s3","--project",project])
            return
        port=self.port.get()
        info=self.chip_info
        if not info or not info.mac or info.chip!="esp32s3" or self.probed!=(port,"esp32s3"):
            self.log("Probe the selected ESP32-S3 before flashing.")
            return
        if self.serial_thread and self.serial_thread.is_alive():
            self.log("Disconnect the serial monitor first.")
            return
        if not messagebox.askyesno("Replace flash layout?",f"{port} · {info.mac}\nThe CLI will read and verify a full backup before writing the selected project. Existing partition layout and files may be replaced. Continue?",parent=self,default="no"):
            return
        self.launch([compiler,"embedded","flash","--project",project,"--port",port,
                     "--expected-mac",info.mac,"--confirm"])

    def embedded(self,flash):
        d=self.doc(); compiler=find_compiler(); idf=os.environ.get('IDF_PATH');port=self.port.get();chip=self.chip.get()
        if not d or not compiler or not idf:self.log('Open Studio from an activated ESP-IDF 5.5 terminal; ensure npp is available.');return
        if not self.save(d) or d.path.suffix.lower()!='.npp':return
        if flash:
            if self.probed!=(port,chip) or not self.chip_info or not self.chip_info.mac:self.log('Probe the selected board first.');return
            original_device=self.chip_info
            if self.serial_thread and self.serial_thread.is_alive():self.log('Disconnect the monitor first.');return
            if not messagebox.askyesno('Full flash warning','ESP-IDF writes bootloader, partition table and app. Existing Pult firmware and storage may be lost. Continue only on a spare board or after a verified complete backup. Proceed?',parent=self):return
        sdk=ROOT/'examples/esp32';build=sdk/('build-studio-'+chip);tool=Path(idf)/'tools/idf.py';env=dict(os.environ,NPP_COMPILER=compiler)
        if not tool.is_file():self.log('Invalid IDF_PATH.');return
        args=[sys.executable,tool,'-C',sdk,'-B',build,'-DIDF_TARGET='+chip,'-DNPP_SOURCE='+str(d.path)]
        def after_build(rc,_):
            if flash and rc==0:
                def after_probe(rc2,output):
                    if rc2==0 and same_device(original_device,parse_probe(output)) and self.port.get()==port:self.launch(args+['-p',port,'flash'],env=env)
                    else:self.log('Chip probe changed; nothing flashed.')
                self.launch([sys.executable,'-m','esptool','--port',port,'flash-id'],done=after_probe)
        self.launch(args+['build'],env=env,done=after_build)
    def serial_connect(self):
        if self.busy or (self.serial_thread and self.serial_thread.is_alive()):return
        if not self.port.get():self.log('Select a serial port.');return
        try:import serial
        except ImportError:self.log('Install serial tools first.');return
        port=self.port.get();baud=int(self.baud.get());self.serial_stop.clear()
        while not self.serial_writes.empty():
            try: self.serial_writes.get_nowait()
            except queue.Empty: break
        def read():
            try:
                stream=serial.Serial(baudrate=baud,timeout=.2,write_timeout=1)
                stream.dtr=False
                stream.rts=False
                stream.port=port
                with stream:
                    self.events.put(('log',f'Serial connected {port} @ {baud}'))
                    while not self.serial_stop.is_set():
                        data=stream.readline(4096)
                        if data:self.events.put(('serial',(port,data.decode('utf-8','replace'))))
                        try: pending=self.serial_writes.get_nowait()
                        except queue.Empty: pending=None
                        if pending is not None: stream.write(pending)
            except (OSError,serial.SerialException) as e:self.events.put(('log',str(e)))
            finally:self.events.put(('log','Serial disconnected'))
        self.serial_thread=threading.Thread(target=read,daemon=True);self.serial_thread.start()
    def serial_disconnect(self):self.serial_stop.set()

    def send_serial(self):
        if not self.serial_thread or not self.serial_thread.is_alive():
            self.log("Connect the serial monitor first.")
            return
        text=simpledialog.askstring("Serial send","Line to send (UTF-8):",parent=self)
        if text is not None and len(text.encode("utf-8")) <= 1024:
            try: self.serial_writes.put_nowait((text+"\n").encode("utf-8"))
            except queue.Full: self.log("Serial send queue is full.")

    def backup_flash(self):
        import hashlib
        import json
        info=self.chip_info
        port=self.port.get()
        if not info or self.probed != (port,info.chip):
            self.log("Probe the board before backup.")
            return
        if self.serial_thread and self.serial_thread.is_alive():
            self.log("Disconnect the serial monitor first.")
            return
        size=flash_bytes(info)
        if not size or not info.mac:
            self.log("Flash size or MAC is unknown. Backup refused.")
            return
        if size not in (2**20,2**21,2**22,2**23,2**24,2**25,2**26):
            self.log("Unsupported flash size.")
            return
        chosen=filedialog.asksaveasfilename(defaultextension=".bin",initialfile="pult-backup.bin",parent=self)
        if not chosen:return
        target=Path(chosen)
        part=target.with_suffix(target.suffix+".partial")
        if target.exists() or part.exists() or target.with_suffix(target.suffix+".json").exists():
            self.log("Choose a new backup name; existing files are preserved.")
            return
        def done(rc,_):
            if rc!=0 or not part.is_file() or part.stat().st_size!=size:
                self.log("Backup incomplete. Partial file is not a valid recovery image.")
                return
            try:
                digest=hashlib.sha256(part.read_bytes()).hexdigest()
                part.rename(target)
                target.with_suffix(target.suffix+".json").write_text(json.dumps(
                    {"chip":info.chip,"mac":info.mac,"size":size,"sha256":digest},indent=2),encoding="utf-8")
                self.log("Verified backup length and SHA-256: "+str(target))
            except OSError as exc:
                self.log("Backup metadata failed: "+str(exc))
        def checked(rc, output):
            if rc==0 and same_device(info,parse_probe(output)) and self.port.get()==port:
                self.launch([sys.executable,"-m","esptool","--chip",info.chip,"--port",port,
                             "--baud","115200","read-flash","0",str(size),part],done=done)
            else:
                self.log("Board identity changed. Backup cancelled.")
        self.launch([sys.executable,"-m","esptool","--port",port,"flash-id"],done=checked)

    def restore_flash(self):
        info=self.chip_info
        port=self.port.get()
        if not info or self.probed != (port,info.chip) or not info.mac:
            self.log("Probe the board before recovery.")
            return
        if self.serial_thread and self.serial_thread.is_alive():
            self.log("Disconnect the serial monitor first.")
            return
        chosen=filedialog.askopenfilename(filetypes=[("Flash backup","*.bin")],parent=self)
        if not chosen:return
        image=Path(chosen)
        try:
            verified_backup(image,info)
        except (OSError,ValueError) as exc:
            self.log("Recovery refused: "+str(exc))
            return
        confirmation=simpledialog.askstring("Full flash recovery",
            "This replaces the entire flash, including files and settings. Type RESTORE to continue:",parent=self)
        if confirmation!="RESTORE":return
        def checked(rc, output):
            if rc!=0 or not same_device(info,parse_probe(output)) or self.port.get()!=port:
                self.log("Board identity changed. Recovery cancelled.")
                return
            try:
                verified_backup(image,info)
            except (OSError,ValueError) as exc:
                self.log("Recovery refused: "+str(exc))
                return
            self.launch([sys.executable,"-m","esptool","--chip",info.chip,"--port",port,
                         "--baud","115200","write-flash","0",image])
        self.launch([sys.executable,"-m","esptool","--port",port,"flash-id"],done=checked)


def smoke():
    app=Studio();app.update()
    assert len(app.side_tabs.tabs())==2
    app.side_tabs.select(1);app.update();app.side_tabs.select(0);app.update()
    assert app.task_status.get()=='Ready'
    app.toggle_sidebar();app.toggle_sidebar()
    app.split();app.minimap();app.update()
    app.fold();app.fold();app.split();app.minimap()
    d=app.doc();assert d and 'Hello' in d.content(); d.text.insert('end','// smoke');app.update();assert d.dirty;d.text.edit_undo();assert not d.dirty;app.switch_theme();app.update();assert detect_chip('Chip type: ESP32-S3 (QFN56)')=='esp32s3';assert detect_chip('Chip type: ESP32-H2') is None;app.destroy();print('Studio GUI smoke: PASS')

if __name__=='__main__':
    if '--smoke' in sys.argv:smoke()
    else:Studio().mainloop()

