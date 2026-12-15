"""Edit GPIO sequences, preview timing and export complete N++ projects."""
import json
from pathlib import Path
import tkinter as tk
from tkinter import ttk, filedialog, messagebox, simpledialog
from firmware_project import PINS, source, export_project


def pulse_model():
    return {"schema":1,"pins":[13],"cycles":3,"watchdog":True,
            "steps":[{"op":"write","pin":13,"high":True},{"op":"delay","ms":50},
                     {"op":"write","pin":13,"high":False},{"op":"delay","ms":950}]}


def timing(model):
    source(model)  # Apply the same strict model validation as export.
    levels = dict.fromkeys(model["pins"], False)
    segments = []
    time = 0
    for step in model["steps"]:
        if step["op"] == "write":
            levels[step["pin"]] = step["high"]
        else:
            end = time + step["ms"]
            segments.append((time, end, levels.copy()))
            time = end
    return segments, time


class SequenceEditor(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("N++ Studio • Firmware sequence designer")
        self.geometry("960x700")
        self.minsize(720,550)
        self.steps = pulse_model()["steps"]
        self.pins = tk.StringVar(value="13")
        self.cycles = tk.StringVar(value="3")
        self.watchdog = tk.BooleanVar(value=True)
        self.pin = tk.StringVar(value="13")
        self.delay = tk.StringVar(value="100")
        self.status = tk.StringVar()
        root = ttk.Frame(self,padding=16)
        root.pack(fill="both",expand=True)
        ttk.Label(root,text="Firmware sequence designer",font=("TkDefaultFont",18,"bold")).pack(anchor="w")
        ttk.Label(root,text="GPIO writes and delays • preview one cycle • verify physical pinout").pack(anchor="w",pady=(0,8))
        config = ttk.Frame(root);config.pack(fill="x")
        ttk.Label(config,text="GPIO pins (comma separated)").pack(side="left")
        ttk.Entry(config,textvariable=self.pins,width=18).pack(side="left",padx=5)
        ttk.Label(config,text="Cycles").pack(side="left")
        ttk.Entry(config,textvariable=self.cycles,width=6).pack(side="left",padx=5)
        ttk.Checkbutton(config,text="Watchdog",variable=self.watchdog).pack(side="left")
        work = ttk.Panedwindow(root,orient="horizontal");work.pack(fill="both",expand=True,pady=8)
        left=ttk.Frame(work);right=ttk.Frame(work);work.add(left,weight=1);work.add(right,weight=2)
        self.listbox=tk.Listbox(left,exportselection=False,height=11)
        self.listbox.pack(fill="both",expand=True)
        add=ttk.Frame(left);add.pack(fill="x",pady=4)
        ttk.Combobox(add,values=PINS,textvariable=self.pin,state="readonly",width=5).pack(side="left")
        ttk.Button(add,text="HIGH",command=lambda:self.write(True)).pack(side="left")
        ttk.Button(add,text="LOW",command=lambda:self.write(False)).pack(side="left")
        delay=ttk.Frame(left);delay.pack(fill="x",pady=4)
        ttk.Entry(delay,textvariable=self.delay,width=8).pack(side="left")
        ttk.Button(delay,text="Add delay (ms)",command=self.add_delay).pack(side="left")
        edit=ttk.Frame(left);edit.pack(fill="x")
        for text,action in (("↑",lambda:self.move(-1)),("↓",lambda:self.move(1)),("Delete",self.remove)):
            ttk.Button(edit,text=text,command=action).pack(side="left")
        self.preview=tk.Text(right,wrap="none",font=("TkFixedFont",10),height=14)
        self.preview.pack(fill="both",expand=True)
        self.wave=tk.Canvas(root,height=145,bg="#172638",highlightthickness=0)
        self.wave.pack(fill="x")
        actions=ttk.Frame(root);actions.pack(fill="x",pady=8)
        for text,action in (("Open model",self.open_model),("Save model",self.save_model),("Export ESP32-S3 project",self.export)):
            ttk.Button(actions,text=text,command=action).pack(side="left",padx=(0,6))
        ttk.Label(root,textvariable=self.status,wraplength=850).pack(anchor="w")
        for var in (self.pins,self.cycles,self.watchdog):
            var.trace_add("write",lambda *_:self.refresh())
        self.wave.bind("<Configure>",lambda _:self.refresh())
        self.refresh()

    def model(self):
        return {"schema":1,"pins":[int(p.strip()) for p in self.pins.get().split(",")],
                "cycles":int(self.cycles.get()),"watchdog":self.watchdog.get(),
                "steps":self.steps}

    def write(self,level):
        if len(self.steps)>=32:return
        try:pin=int(self.pin.get())
        except ValueError:return
        self.steps.append({"op":"write","pin":pin,"high":level});self.refresh()

    def add_delay(self):
        if len(self.steps)>=32:return
        try:ms=int(self.delay.get())
        except ValueError:self.status.set("Enter an integer delay");return
        if not 1<=ms<=2000:self.status.set("Delay must be 1–2000 ms");return
        self.steps.append({"op":"delay","ms":ms});self.refresh()

    def move(self,delta):
        selection=self.listbox.curselection()
        if not selection:return
        i=selection[0];j=i+delta
        if not 0<=j<len(self.steps):return
        self.steps[i],self.steps[j]=self.steps[j],self.steps[i]
        self.refresh();self.listbox.selection_set(j)

    def remove(self):
        selection=self.listbox.curselection()
        if selection:self.steps.pop(selection[0]);self.refresh()

    def refresh(self):
        selected=self.listbox.curselection()
        self.listbox.delete(0,"end")
        for i,step in enumerate(self.steps):
            label=f"GPIO {step['pin']} → {'HIGH' if step['high'] else 'LOW'}" if step["op"]=="write" else f"Delay {step['ms']} ms"
            self.listbox.insert("end",f"{i+1:02d}  {label}")
        if selected and selected[0]<len(self.steps):self.listbox.selection_set(selected[0])
        self.wave.delete("all")
        self.preview.configure(state="normal");self.preview.delete("1.0","end")
        try:
            model=self.model();code=source(model);segments,total=timing(model)
        except (ValueError,TypeError) as error:
            self.status.set(str(error));self.preview.configure(state="disabled");return
        self.preview.insert("1.0",code);self.preview.configure(state="disabled")
        width=max(100,self.wave.winfo_width()-100)
        row_height=16
        for row,pin in enumerate(model["pins"]):
            y=12+row*row_height
            self.wave.create_text(8,y+5,anchor="w",text=f"GPIO {pin}",fill="white")
            points=[(76,y+8)]
            for start,end,levels in segments:
                low=y+8;high=y-2;level=high if levels[pin] else low
                x1=76+width*start/max(1,total);x2=76+width*end/max(1,total)
                points.extend(((x1,points[-1][1]),(x1,level),(x2,level)))
            if len(points)>1:self.wave.create_line(*[v for point in points for v in point],fill="#7ee0c3",width=2)
        self.status.set(f"Cycle delay: {total} ms · total: {total*model['cycles']} ms · {len(self.steps)} steps")

    def open_model(self):
        path=filedialog.askopenfilename(filetypes=[("N++ program JSON","*.json")])
        if not path:return
        try:
            with Path(path).open("rb") as stream:raw=stream.read(65537)
            if len(raw)>65536:raise ValueError("model too large")
            model=json.loads(raw);source(model)
        except (ValueError,OSError) as error:messagebox.showerror("Open failed",str(error));return
        self.steps=model["steps"];self.pins.set(",".join(map(str,model["pins"])))
        self.cycles.set(str(model["cycles"]));self.watchdog.set(model["watchdog"]);self.refresh()

    def save_model(self):
        try:model=self.model();source(model)
        except ValueError as error:messagebox.showerror("Invalid model",str(error));return
        path=filedialog.asksaveasfilename(defaultextension=".json",filetypes=[("N++ program JSON","*.json")])
        if not path:return
        try:
            with Path(path).open("x",encoding="utf-8") as stream:json.dump(model,stream,indent=2)
        except OSError as error:messagebox.showerror("Save failed",str(error));return
        self.status.set("Model saved")

    def export(self):
        parent=filedialog.askdirectory(title="Choose parent directory")
        if not parent:return
        name=simpledialog.askstring("New project","Lowercase project name:",parent=self)
        if not name:return
        try:path=export_project(Path(parent)/name,name,self.model())
        except (ValueError,OSError) as error:messagebox.showerror("Export failed",str(error));return
        self.status.set(f"Exported {path}. No hardware was flashed.")


if __name__=="__main__":
    SequenceEditor().mainloop()
