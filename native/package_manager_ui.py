"""Studio package manager UI. Explicit, pinned registry reads and installs."""
import argparse
import queue
import threading
from pathlib import Path
import tkinter as tk
from tkinter import ttk, filedialog, messagebox
import subprocess
from pkg_registry import search, get
from pkg_archive import inspect, read_limited, install, DIGEST


class PackageManager(tk.Tk):
    def __init__(self, compiler, project):
        super().__init__()
        self.title("N++ Studio | Packages")
        self.geometry("900x650")
        self.minsize(720,520)
        self.compiler=compiler
        self.project=tk.StringVar(value=str(project))
        self.url=tk.StringVar()
        self.digest=tk.StringVar()
        self.query=tk.StringVar()
        self.status=tk.StringVar(value="Select a trusted registry index or local archive.")
        self.rows={}
        self.snapshot=None
        self.busy=False
        self.results=queue.Queue()
        self.controls=[]
        root=ttk.Frame(self,padding=16);root.pack(fill="both",expand=True)
        ttk.Label(root,text="Package Manager",font=("TkDefaultFont",20,"bold")).pack(anchor="w")
        ttk.Label(root,text="Exact versions • verified SHA-256 • no automatic execution").pack(anchor="w")
        for label,var in (("Consumer project",self.project),("HTTPS index URL",self.url),("Trusted index SHA-256",self.digest),("Search name",self.query)):
            row=ttk.Frame(root);row.pack(fill="x",pady=4)
            ttk.Label(row,text=label,width=23).pack(side="left")
            entry=ttk.Entry(row,textvariable=var);entry.pack(side="left",fill="x",expand=True)
            self.controls.append(entry)
            if var is self.project:
                b=ttk.Button(row,text="Browse",command=self.browse);b.pack(side="left");self.controls.append(b)
        actions=ttk.Frame(root);actions.pack(fill="x",pady=6)
        for label,action in (("Search registry",self.search),("Install selected",self.install_selected),
                             ("Install local .nxpkg",self.local),("List installed",lambda:self.command("list")),
                             ("Verify project",lambda:self.command("verify"))):
            b=ttk.Button(actions,text=label,command=action);b.pack(side="left",padx=2);self.controls.append(b)
        self.table=ttk.Treeview(root,columns=("name","version","digest"),show="headings",height=9,selectmode="browse")
        for key,label,width in (("name","Package",170),("version","Version",130),("digest","Archive SHA-256",520)):
            self.table.heading(key,text=label);self.table.column(key,width=width)
        self.table.pack(fill="both",expand=True)
        self.log=tk.Text(root,height=8,wrap="word",font=("TkFixedFont",10));self.log.pack(fill="both",expand=True,pady=8)
        ttk.Label(root,textvariable=self.status,wraplength=840).pack(anchor="w")
        self.protocol("WM_DELETE_WINDOW",self.close)
        self.after(80,self.poll)

    def close(self):
        if self.busy:
            self.status.set("An operation is active; close after it completes.")
        else:
            self.destroy()

    def browse(self):
        path=filedialog.askdirectory(initialdir=self.project.get())
        if path:self.project.set(path)

    def target(self):
        target=Path(self.project.get()).resolve()
        if not (target/"npp.toml").is_file():raise ValueError("Choose a project containing npp.toml")
        return target

    def trust(self):
        url,digest=self.url.get().strip(),self.digest.get().strip()
        if not DIGEST.fullmatch(digest):raise ValueError("Enter independently trusted index SHA-256 (64 lowercase hex)")
        return url,digest

    def submit(self,kind,operation):
        if self.busy:return
        self.busy=True
        for control in self.controls:control.state(["disabled"])
        self.status.set("Operation in progress…")
        def worker():
            try:self.results.put((kind,True,operation()))
            except Exception as error:self.results.put((kind,False,str(error)))
        threading.Thread(target=worker,daemon=True).start()

    def poll(self):
        while not self.results.empty():
            kind,ok,value=self.results.get_nowait()
            self.busy=False
            for control in self.controls:control.state(["!disabled"])
            if not ok:
                self.status.set("Operation failed: "+str(value))
                continue
            if kind=="search":
                records,self.snapshot=value
                self.rows={}
                self.table.delete(*self.table.get_children())
                for i,record in enumerate(records):
                    item=str(i)
                    self.rows[item]=record
                    self.table.insert("","end",iid=item,values=(record["name"],record["version"],record["sha256"]))
                self.status.set(f"{len(records)} verified catalog entries")
            else:
                self.log.delete("1.0","end");self.log.insert("1.0",str(value))
                self.status.set("Operation completed")
        self.after(80,self.poll)

    def search(self):
        try:url,digest=self.trust()
        except ValueError as error:self.status.set(str(error));return
        query=self.query.get().strip()
        self.snapshot=None
        self.submit("search",lambda:(search(url,digest,query),(url,digest)))

    def install_selected(self):
        selected=self.table.selection()
        if not selected or self.snapshot is None:return
        entry=self.rows[selected[0]]
        try:
            url,digest=self.trust();target=self.target()
            if (url,digest)!=self.snapshot:raise ValueError("Registry changed; search again")
        except ValueError as error:self.status.set(str(error));return
        name,version=entry["name"],entry["version"]
        if not messagebox.askyesno("Install package?",
            f"{name} {version}\nInto: {target}\n\nReview and trust the source before compiling. This modifies vendor, manifest and lockfile.",parent=self,default="no"):
            return
        self.submit("install",lambda:get(url,digest,name,version,self.compiler,target))

    def local(self):
        try:target=self.target()
        except ValueError as error:self.status.set(str(error));return
        filename=filedialog.askopenfilename(filetypes=[("N++ package","*.nxpkg")])
        if not filename:return
        from tkinter import simpledialog
        digest=simpledialog.askstring("Trusted SHA-256","Archive SHA-256 from an independent trusted source:",parent=self)
        if digest is None:return
        digest=digest.strip()
        if not DIGEST.fullmatch(digest):self.status.set("Invalid SHA-256");return
        if not messagebox.askyesno("Install local archive?",f"{filename}\nInto: {target}\n\nThis modifies the project.",parent=self,default="no"):return
        self.submit("install",lambda:install(filename,digest,self.compiler,target))

    def command(self,action):
        try:target=self.target()
        except ValueError as error:self.status.set(str(error));return
        def run():
            result=subprocess.run([self.compiler,"pkg",action],cwd=target,text=True,capture_output=True,timeout=60)
            if result.returncode:raise ValueError(result.stderr or result.stdout or f"Exit {result.returncode}")
            return result.stdout
        self.submit(action,run)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler",required=True)
    parser.add_argument("--project",default=".")
    args=parser.parse_args()
    PackageManager(args.compiler,args.project).mainloop()


if __name__=="__main__":
    main()
