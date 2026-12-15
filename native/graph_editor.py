"""Interactive control-flow graph editor for N++ Studio."""
import json
from pathlib import Path
import tkinter as tk
from tkinter import ttk, filedialog, messagebox, simpledialog
from firmware_graph import example, load, validate, source, simulate, export, MAX_NODES
from firmware_project import PINS

COLORS = {"start":"#20654f","end":"#75434e","write":"#28577a","delay":"#62537d","input":"#8a602f"}
W,H=150,64


class GraphEditor(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("N++ Studio | Firmware Graph")
        self.geometry("1140x760")
        self.minsize(850,600)
        self.model=example()
        self.selected=None
        self.drag=None
        self.connecting=None
        self.cycles=tk.StringVar(value="3")
        self.kind=tk.StringVar(value="write")
        self.port=tk.StringVar(value="next")
        self.status=tk.StringVar(value="Drag a node. Select source, choose port, then Connect and click target.")
        root=ttk.Frame(self,padding=12);root.pack(fill="both",expand=True)
        ttk.Label(root,text="Firmware Graph",font=("TkDefaultFont",20,"bold")).pack(anchor="w")
        ttk.Label(root,text="Control flow, not electrical wiring. No hardware writes from this editor.").pack(anchor="w")
        bar=ttk.Frame(root);bar.pack(fill="x",pady=8)
        ttk.Combobox(bar,textvariable=self.kind,values=("write","delay","input","start","end"),state="readonly",width=9).pack(side="left")
        for label,action in (("Add",self.add),("Edit",self.edit),("Delete",self.delete)):
            ttk.Button(bar,text=label,command=action).pack(side="left",padx=2)
        ttk.Combobox(bar,textvariable=self.port,values=("next","high","low"),state="readonly",width=6).pack(side="left",padx=6)
        ttk.Button(bar,text="Connect",command=self.begin_connect).pack(side="left")
        ttk.Button(bar,text="Remove connection",command=self.disconnect).pack(side="left",padx=2)
        ttk.Label(bar,text="Cycles").pack(side="left",padx=(8,2))
        ttk.Entry(bar,textvariable=self.cycles,width=5).pack(side="left")
        work=ttk.Panedwindow(root,orient="horizontal");work.pack(fill="both",expand=True)
        left=ttk.Frame(work);right=ttk.Frame(work);work.add(left,weight=3);work.add(right,weight=2)
        self.canvas=tk.Canvas(left,bg="#172638",highlightthickness=0,scrollregion=(0,0,4200,4200))
        sx=ttk.Scrollbar(left,orient="horizontal",command=self.canvas.xview)
        sy=ttk.Scrollbar(left,orient="vertical",command=self.canvas.yview)
        self.canvas.configure(xscrollcommand=sx.set,yscrollcommand=sy.set)
        sx.pack(side="bottom",fill="x");sy.pack(side="right",fill="y");self.canvas.pack(fill="both",expand=True)
        self.canvas.bind("<Button-1>",self.press);self.canvas.bind("<B1-Motion>",self.motion)
        self.canvas.bind("<ButtonRelease-1>",lambda _:setattr(self,"drag",None))
        self.output=tk.Text(right,wrap="none",font=("TkFixedFont",10))
        self.output.pack(fill="both",expand=True)
        actions=ttk.Frame(root);actions.pack(fill="x",pady=8)
        for label,action in (("New example",self.reset),("Open",self.open),("Save graph",self.save),("Preview N++",self.preview),("Simulate inputs",self.simulate),("Export project",self.export)):
            ttk.Button(actions,text=label,command=action).pack(side="left",padx=3)
        ttk.Label(root,textvariable=self.status,wraplength=1050).pack(anchor="w")
        self.draw()

    def node(self,ident):
        return next((n for n in self.model["nodes"] if n["id"]==ident),None)

    def coordinates(self,event):
        return self.canvas.canvasx(event.x),self.canvas.canvasy(event.y)

    def draw(self):
        c=self.canvas;c.delete("all")
        for edge in self.model["edges"]:
            a,b=self.node(edge["from"]),self.node(edge["to"])
            if not a or not b:continue
            x1,y1=a["x"]+W,a["y"]+H/2
            x2,y2=b["x"],b["y"]+H/2
            color={"high":"#78dfa7","low":"#f1bc72"}.get(edge["port"],"#a8c0d8")
            c.create_line(x1,y1,(x1+x2)/2,y1,(x1+x2)/2,y2,x2,y2,fill=color,width=2,arrow="last")
            c.create_text((x1+x2)/2,(y1+y2)/2-8,text=edge["port"],fill=color,font=("TkDefaultFont",9))
        for n in self.model["nodes"]:
            x,y=n["x"],n["y"];ident=n["id"];kind=n["kind"]
            detail=""
            if kind=="write":detail=f"GPIO {n['pin']}  {'HIGH' if n['high'] else 'LOW'}"
            if kind=="input":detail=f"GPIO {n['pin']}  high / low"
            if kind=="delay":detail=f"{n['ms']} ms"
            c.create_rectangle(x,y,x+W,y+H,fill=COLORS[kind],outline="#eaf3ff" if ident==self.selected else "#526981",width=3 if ident==self.selected else 1)
            c.create_text(x+10,y+12,anchor="nw",text=f"{ident} · {kind.upper()}",fill="white",font=("TkDefaultFont",11,"bold"))
            c.create_text(x+10,y+37,anchor="nw",text=detail,fill="#e1edfc")

    def press(self,event):
        x,y=self.coordinates(event)
        hit=next((n for n in reversed(self.model["nodes"]) if n["x"]<=x<=n["x"]+W and n["y"]<=y<=n["y"]+H),None)
        if self.connecting is not None:
            a,port=self.connecting;self.connecting=None
            if hit and hit["id"]!=a:
                self.model["edges"]=[e for e in self.model["edges"] if (e["from"],e["port"])!=(a,port)]
                self.model["edges"].append({"from":a,"port":port,"to":hit["id"]})
                self.status.set("Connected. Preview checks the whole graph.")
            self.draw();return
        self.selected=hit["id"] if hit else None
        self.drag=(x-hit["x"],y-hit["y"]) if hit else None
        if hit:self.port.set("high" if hit["kind"]=="input" else "next")
        self.draw()

    def motion(self,event):
        n=self.node(self.selected)
        if n is None or self.drag is None:return
        x,y=self.coordinates(event)
        n["x"]=int(max(0,min(4000,x-self.drag[0])))
        n["y"]=int(max(0,min(4000,y-self.drag[1])))
        self.draw()

    def properties(self,kind,old=None):
        old=old or {}
        if kind in ("input","write"):
            pin=simpledialog.askinteger("GPIO","Example pin: "+", ".join(map(str,PINS)),initialvalue=old.get("pin",13),parent=self)
            if pin is None:return None
            if pin not in PINS:raise ValueError("Unsupported example GPIO")
            if kind=="input":return {"pin":pin}
            high=messagebox.askyesnocancel("Output level","HIGH? Choose No for LOW.",parent=self)
            return None if high is None else {"pin":pin,"high":high}
        if kind=="delay":
            ms=simpledialog.askinteger("Delay","Milliseconds",initialvalue=old.get("ms",100),minvalue=1,maxvalue=2000,parent=self)
            return None if ms is None else {"ms":ms}
        return {}

    def add(self):
        used={n["id"] for n in self.model["nodes"]}
        ident=next((i for i in range(1,MAX_NODES+1) if i not in used),None)
        if ident is None:self.status.set("Node limit reached");return
        kind=self.kind.get()
        try:props=self.properties(kind)
        except ValueError as error:self.status.set(str(error));return
        if props is None:return
        self.model["nodes"].append(dict(id=ident,kind=kind,x=int(self.canvas.canvasx(40)),y=int(self.canvas.canvasy(40)),**props))
        self.selected=ident;self.draw()

    def edit(self):
        n=self.node(self.selected)
        if not n:return
        try:props=self.properties(n["kind"],n)
        except ValueError as error:self.status.set(str(error));return
        if props is not None:n.update(props);self.draw()

    def delete(self):
        ident=self.selected
        self.model["nodes"]=[n for n in self.model["nodes"] if n["id"]!=ident]
        self.model["edges"]=[e for e in self.model["edges"] if ident not in (e["from"],e["to"])]
        self.selected=None;self.connecting=None;self.draw()

    def begin_connect(self):
        n=self.node(self.selected)
        if not n:return
        port=self.port.get()
        allowed=("high","low") if n["kind"]=="input" else () if n["kind"]=="end" else ("next",)
        if port not in allowed:self.status.set("Choose a valid output port");return
        self.connecting=(n["id"],port);self.status.set("Click the destination node to connect")

    def disconnect(self):
        self.model["edges"]=[e for e in self.model["edges"] if (e["from"],e["port"])!=(self.selected,self.port.get())]
        self.connecting=None;self.draw()

    def checked(self):
        self.model["cycles"]=int(self.cycles.get())
        validate(self.model)
        return self.model

    def show(self,value):
        self.output.delete("1.0","end");self.output.insert("1.0",value)

    def preview(self):
        try:self.show(source(self.checked()));self.status.set("Graph valid")
        except ValueError as error:self.status.set(str(error))

    def simulate(self):
        try:
            model=self.checked();_,_,_,pins,_=validate(model);levels={}
            for pin in pins:
                value=messagebox.askyesnocancel("Virtual input",f"GPIO {pin}: HIGH? No = LOW.",parent=self)
                if value is None:return
                levels[pin]=value
            result=simulate(model,levels)
            self.show(json.dumps(result,indent=2));self.status.set(f"Virtual run: {result['duration_ms']} ms")
        except ValueError as error:self.status.set(str(error))

    def reset(self):
        if not messagebox.askyesno("Replace graph?","Discard the current canvas?",parent=self):return
        self.model=example();self.cycles.set("3");self.selected=None;self.connecting=None;self.draw()

    def open(self):
        path=filedialog.askopenfilename(filetypes=[("Graph JSON","*.json")])
        if not path:return
        try:model=load(path)
        except (ValueError,OSError) as error:self.status.set(str(error));return
        self.model=model;self.cycles.set(str(model["cycles"]));self.selected=None;self.connecting=None;self.draw()

    def save(self):
        try:model=self.checked()
        except ValueError as error:self.status.set(str(error));return
        path=filedialog.asksaveasfilename(defaultextension=".json",filetypes=[("Graph JSON","*.json")])
        if not path:return
        try:
            with Path(path).open("x",encoding="utf-8") as stream:json.dump(model,stream,indent=2)
        except OSError as error:self.status.set(str(error));return
        self.status.set("Graph saved")

    def export(self):
        try:model=self.checked()
        except ValueError as error:self.status.set(str(error));return
        parent=filedialog.askdirectory()
        if not parent:return
        name=simpledialog.askstring("New project","Lowercase project name:",parent=self)
        if not name:return
        try:path=export(Path(parent)/name,name,model)
        except (ValueError,OSError) as error:self.status.set(str(error));return
        self.status.set(f"Exported {path}. No hardware was flashed.")


if __name__=="__main__":
    GraphEditor().mainloop()
