"""Editor intelligence, project tools and serial plotter for Studio."""
from __future__ import annotations

import json
import math
import os
import re
from collections import deque
from pathlib import Path
import tkinter as tk
from tkinter import ttk, filedialog, messagebox, simpledialog

from studio_lsp import LanguageServer, local_path, utf16_length, offset_from_utf16

class IdeFeatures:
    def init_ide(self, compiler):
        self.lsp = None
        self.lsp_docs = {}
        self.diagnostics = {}
        self.compiler_locator = compiler
        self.completion_popup = None
        self.samples = deque(maxlen=240)
        self.plot_window = None
        self.plot_canvas = None
        self.auto_lsp = True
        self.lsp_timer = self.after(350, self.sync_lsp)
        self.bind("<Control-space>", lambda e: self.intelligence("completion"))
        self.bind("<F12>", lambda e: self.intelligence("definition"))
        self.bind("<F2>", lambda e: self.intelligence("rename"))
        self.bind("<Control-Shift-f>", lambda e: self.project_search())
        self.bind("<Control-Shift-o>", lambda e: self.intelligence("documentSymbol"))
        self.bind("<Control-Shift-s>", lambda e: self.save_all())

    def ide_menu(self, menu):
        project = tk.Menu(menu, tearoff=False)
        menu.add_cascade(label="Project", menu=project)
        project.add_command(label="Create N++ project…", command=self.new_project)
        project.add_command(label="Save all", command=self.save_all)
        project.add_command(label="Find in project…", command=self.project_search)
        project.add_command(label="Git status", command=lambda: self.launch(["git", "status", "--short", "--branch"], cwd=self.workspace))
        project.add_command(label="Git diff", command=lambda: self.launch(["git", "diff", "--no-ext-diff"], cwd=self.workspace))
        for label, args in (
            ("Run project tests", ["test"]),
            ("List packages", ["pkg", "list"]),
            ("Verify packages", ["pkg", "verify"]),
            ("Compiler doctor", ["doctor"]),
        ):
            project.add_command(label=label, command=lambda a=args: self.project_command(a))
        code = tk.Menu(menu, tearoff=False)
        menu.add_cascade(label="Code", menu=code)
        for label, method, shortcut in (
            ("Completion", "completion", "Ctrl+Space"),
            ("Go to definition", "definition", "F12"),
            ("Rename symbol", "rename", "F2"),
            ("Signature", "signatureHelp", ""),
            ("Hover documentation", "hover", ""),
            ("Document outline", "documentSymbol", "Ctrl+Shift+O"),
            ("References", "references", ""),
            ("Format buffer", "formatting", ""),
        ):
            code.add_command(label=label, accelerator=shortcut,
                             command=lambda m=method: self.intelligence(m))
        code.add_command(label="Restart language server", command=self.restart_lsp)
        device = tk.Menu(menu, tearoff=False)
        menu.add_cascade(label="Device", menu=device)
        device.add_command(label="Serial plotter", command=self.open_plotter)
        device.add_command(label="Send serial line…", command=self.send_serial)
        device.add_command(label="Inspect ESP32 / flash size", command=self.probe)
        device.add_command(label="Backup flash…", command=self.backup_flash)
        device.add_command(label="Restore verified backup…", command=self.restore_flash)
        code.add_command(label="Find and replace…", command=self.replace_text)

    def restart_lsp(self):
        if self.lsp:
            self.lsp.close()
        self.lsp = None
        self.lsp_docs.clear()
        self.diagnostics.clear()
        for d in self.documents():
            d.text.tag_remove("diagnostic", "1.0", "end")
        self.auto_lsp = True

    def sync_lsp(self):
        self.lsp_timer = self.after(350, self.sync_lsp)
        docs = {d.path.as_uri(): d for d in self.documents()
                if d.path and d.path.suffix.lower() == ".npp"}
        if not self.auto_lsp or (not docs and not self.lsp):
            return
        if not self.lsp:
            compiler = self.compiler_locator()
            if not compiler:
                return
            try:
                self.lsp = LanguageServer(compiler, self.workspace, self.events)
            except OSError as exc:
                self.log("LSP: " + str(exc))
                self.auto_lsp = False
                return
        for uri in set(self.lsp_docs) - set(docs):
            self.lsp.notify("textDocument/didClose", {"textDocument": {"uri": uri}})
            del self.lsp_docs[uri]
            self.diagnostics.pop(uri, None)
        for uri, doc in docs.items():
            source = doc.content()
            if len(source) > 500_000:
                continue
            previous = self.lsp_docs.get(uri)
            if previous is None:
                self.lsp_docs[uri] = (1, source)
                self.lsp.notify("textDocument/didOpen", {"textDocument": {
                    "uri": uri, "languageId": "npp", "version": 1, "text": source}})
            elif previous[1] != source:
                version = previous[0] + 1
                self.lsp_docs[uri] = (version, source)
                self.lsp.notify("textDocument/didChange", {
                    "textDocument": {"uri": uri, "version": version},
                    "contentChanges": [{"text": source}]})

    def lsp_event(self, kind, payload):
        server, value = payload
        if server is not self.lsp:
            return
        if kind == "lsp_error":
            self.log("LSP: " + value)
            self.restart_lsp()
            self.auto_lsp = False
            return
        if value.get("method") == "textDocument/publishDiagnostics":
            params = value["params"]
            self.diagnostics[params["uri"]] = params["diagnostics"]
            self.render_problems()
        else:
            server.receive(value)

    @staticmethod
    def tk_index(doc, pos):
        row = pos["line"] + 1
        text = doc.text.get(f"{row}.0", f"{row}.end")
        return f"{row}.0+{offset_from_utf16(text, pos['character'])}c"

    def render_problems(self):
        if not hasattr(self, "problems"):
            return
        self.problems.delete(*self.problems.get_children())
        self.problem_locations = {}
        for doc in self.documents():
            doc.text.tag_remove("diagnostic", "1.0", "end")
            doc.text.tag_configure("diagnostic", underline=True, foreground="#f17b83")
            if not doc.path:
                continue
            uri = doc.path.as_uri()
            for item in self.diagnostics.get(uri, []):
                r = item["range"]
                start, end = self.tk_index(doc, r["start"]), self.tk_index(doc, r["end"])
                doc.text.tag_add("diagnostic", start, end)
                node = self.problems.insert("", "end", values=(
                    doc.path.name, r["start"]["line"] + 1,
                    item.get("code", ""), item.get("message", "")))
                self.problem_locations[node] = {"uri": uri, "range": r}
        self.bottom_tabs.tab(self.problems, text=f"Problems ({len(self.problem_locations)})")

    def navigate(self, location):
        if not location:
            return
        path = local_path(location.get("uri", ""))
        if path is None or not path.is_file():
            return
        self.open_file(path)
        doc = self.doc()
        if doc and doc.path == path.resolve():
            index = self.tk_index(doc, location["range"]["start"])
            doc.text.mark_set("insert", index)
            doc.text.see(index)
            doc.text.focus_set()

    def intelligence(self, method):
        doc = self.doc()
        if not doc or not doc.path or doc.path.suffix.lower() != ".npp":
            self.log("Save an N++ file before using language intelligence.")
            return "break"
        if len(doc.content()) > 500_000:
            self.log("Language intelligence is disabled for files over 500 KB.")
            return "break"
        if not self.lsp:
            self.log("Language server is starting or unavailable. Use Code > Restart language server.")
            return "break"
        # Flush the current buffer before the request.
        uri = doc.path.as_uri()
        source = doc.content()
        old = self.lsp_docs.get(uri)
        if not old:
            self.lsp_docs[uri] = (1, source)
            self.lsp.notify("textDocument/didOpen", {"textDocument": {
                "uri": uri, "languageId": "npp", "version": 1, "text": source}})
        elif old[1] != source:
            self.lsp_docs[uri] = (old[0] + 1, source)
            self.lsp.notify("textDocument/didChange", {"textDocument": {
                "uri": uri, "version": old[0] + 1}, "contentChanges": [{"text": source}]})
        cursor = doc.text.index("insert")
        snapshots = {d.path.as_uri():d.content() for d in self.documents() if d.path}
        row = int(cursor.split(".")[0])
        params = {"textDocument": {"uri": uri}, "position": {
            "line": row - 1, "character": utf16_length(doc.text.get(f"{row}.0", cursor))}}
        if method == "rename":
            name = simpledialog.askstring("Rename symbol", "New identifier:", parent=self)
            if not name or not re.fullmatch(r"[A-Za-z_][A-Za-z_0-9]*", name):
                return "break"
            params["newName"] = name
        if method == "references":
            params["context"] = {"includeDeclaration": True}
        if method == "formatting":
            params["options"] = {"tabSize": 4, "insertSpaces": True}

        def reply(result):
            if not doc.winfo_exists() or doc.content() != source:
                return
            if method == "completion":
                self.show_completion(doc, cursor, result)
            elif method == "definition":
                self.navigate(result[0] if isinstance(result, list) and result else result)
            elif method in ("hover", "signatureHelp"):
                if not result:
                    self.log("No information at cursor.")
                else:
                    content = result.get("contents", result.get("signatures", result))
                    if isinstance(content, dict):
                        content = content.get("value", content)
                    self.log(str(content))
            elif method in ("references", "documentSymbol"):
                locations = []
                for item in result or []:
                    location = item.get("location", item)
                    if "range" in location:
                        locations.append((item.get("name", "Reference"),
                                          {"uri": location.get("uri", uri), "range": location["range"]}))
                self.show_locations(method, locations)
            elif method == "formatting":
                self.apply_edits(doc, result or [])
            elif method == "rename" and result:
                changes = result.get("changes", {})
                # Refuse edits to unopened files to avoid silently rewriting disk.
                opened = {d.path.as_uri(): d for d in self.documents() if d.path}
                if not changes or any(key not in opened or key not in snapshots or opened[key].content()!=snapshots[key] for key in changes):
                    self.log("Rename spans unopened or changed files. Open all affected documents and retry.")
                    return
                if messagebox.askyesno("Rename", f"Apply edits to {len(changes)} open file(s)?", parent=self):
                    for key, edits in changes.items():
                        self.apply_edits(opened[key], edits)

        self.lsp.request("textDocument/" + method, params, reply)
        return "break"

    def apply_edits(self, doc, edits):
        doc.text.edit_separator()
        for edit in sorted(edits, key=lambda e: (e["range"]["start"]["line"], e["range"]["start"]["character"]), reverse=True):
            r = edit["range"]
            start, end = self.tk_index(doc, r["start"]), self.tk_index(doc, r["end"])
            doc.text.delete(start, end)
            doc.text.insert(start, edit["newText"])
        doc.text.edit_separator()

    def show_completion(self, doc, cursor, result):
        items = result.get("items", []) if isinstance(result, dict) else result or []
        if not items:
            return
        if self.completion_popup and self.completion_popup.winfo_exists():
            self.completion_popup.destroy()
        win = tk.Toplevel(self)
        self.completion_popup = win
        win.title("N++ completion")
        win.transient(self)
        box = tk.Listbox(win, font=self.codefont, width=48, height=min(len(items), 10))
        box.pack(fill="both", expand=True)
        for item in items[:200]:
            box.insert("end", item["label"])
        box.selection_set(0)
        box.focus_set()
        def accept(_=None):
            selected = box.curselection()
            if selected and doc.winfo_exists() and doc.text.index("insert") == cursor:
                item = items[selected[0]]
                prefix = re.search(r"[A-Za-z_][A-Za-z_0-9]*$", doc.text.get("insert linestart", "insert"))
                if prefix:
                    doc.text.delete(f"insert-{len(prefix[0])}c", "insert")
                doc.text.insert("insert", item.get("insertText", item["label"]))
                doc.text.focus_set()
            win.destroy()
        box.bind("<Return>", accept)
        box.bind("<Double-1>", accept)
        box.bind("<Escape>", lambda e: win.destroy())

    def show_locations(self, title, locations):
        win = tk.Toplevel(self)
        win.title(title)
        win.geometry("720x340")
        box = tk.Listbox(win, font=self.codefont)
        box.pack(fill="both", expand=True)
        for label, loc in locations:
            path = local_path(loc["uri"])
            box.insert("end", f"{label} | {path} : {loc['range']['start']['line']+1}")
        def select(_):
            selected = box.curselection()
            if selected:
                self.navigate(locations[selected[0]][1])
        box.bind("<Double-1>", select)
        box.bind("<Return>", select)

    def save_all(self):
        for d in self.documents():
            if d.dirty and not self.save(d):
                break

    def project_command(self, args):
        compiler = self.compiler_locator()
        if compiler:
            self.launch([compiler, *args], cwd=self.workspace)
        else:
            self.log("N++ compiler not found.")

    def new_project(self):
        base = filedialog.askdirectory(parent=self, title="Parent directory")
        if not base:
            return
        name = simpledialog.askstring("New project", "Project name:", parent=self)
        if not name or not re.fullmatch(r"[A-Za-z][A-Za-z0-9_-]{0,63}", name):
            return
        target = Path(base) / name
        if target.exists():
            self.log("Project already exists.")
            return
        compiler = self.compiler_locator()
        if not compiler:
            return
        def done(rc, _):
            if rc == 0:
                self.workspace = target
                self.refresh_files()
                self.restart_lsp()
                entry = target / "src/main.npp"
                if entry.is_file():
                    self.open_file(entry)
        self.launch([compiler, "new", name, "--template", "cli"], cwd=base, done=done)

    def project_search(self):
        query = simpledialog.askstring("Find in project", "Literal search:", parent=self)
        if not query:
            return "break"
        locations = []
        # Search only files already indexed in the bounded project browser.
        for path in self.file_nodes.values():
            try:
                if path.stat().st_size > 500_000:
                    continue
                text = path.read_text(encoding="utf-8")
            except (OSError, UnicodeError):
                continue
            for row, line in enumerate(text.splitlines()):
                column = line.find(query)
                if column >= 0:
                    locations.append((line.strip()[:70], {"uri": path.resolve().as_uri(),
                        "range": {"start": {"line": row, "character": utf16_length(line[:column])}}}))
                    if len(locations) >= 500:
                        break
            if len(locations) >= 500:
                break
        self.show_locations("Project search (up to 500 matches)", locations)
        return "break"

    def serial_value(self, line):
        # Only plain numeric lines are plotted; log arbitrary serial data normally.
        try:
            value = float(line.strip())
        except ValueError:
            return
        if math.isfinite(value):
            self.samples.append(value)
            self.draw_plot()

    def open_plotter(self):
        if self.plot_window and self.plot_window.winfo_exists():
            self.plot_window.lift()
            return
        self.plot_window = tk.Toplevel(self)
        self.plot_window.title("Serial plotter — one number per line")
        self.plot_window.geometry("720x360")
        self.plot_canvas = tk.Canvas(self.plot_window, background="#111720", highlightthickness=0)
        self.plot_canvas.pack(fill="both", expand=True)
        self.plot_canvas.bind("<Configure>", lambda e: self.draw_plot())
        self.draw_plot()

    def draw_plot(self):
        c = self.plot_canvas
        if not c or not c.winfo_exists():
            return
        c.delete("all")
        width, height = c.winfo_width(), c.winfo_height()
        if len(self.samples) < 2:
            c.create_text(width/2, height/2, text="Waiting for numeric serial data", fill="#c6d4e4")
            return
        lo, hi = min(self.samples), max(self.samples)
        span = hi-lo or 1
        points = []
        for i, value in enumerate(self.samples):
            points.extend((48 + i * max(1,width-65)/(len(self.samples)-1),
                           20 + (hi-value)*max(1,height-55)/span))
        c.create_text(8, 12, text=f"{hi:.4g}", anchor="nw", fill="#91a2b9")
        c.create_text(8, height-34, text=f"{lo:.4g}", anchor="nw", fill="#91a2b9")
        c.create_line(*points, fill="#68b5ff", width=2)

    def replace_text(self):
        doc=self.doc()
        if not doc:return
        query=simpledialog.askstring("Find and replace","Find literal text:",parent=self)
        if not query:return
        replacement=simpledialog.askstring("Find and replace","Replace with:",parent=self)
        if replacement is None:return
        source=doc.content()
        count=source.count(query)
        if count and messagebox.askyesno("Replace",f"Replace {count} occurrence(s) in this buffer?",parent=self):
            doc.text.edit_separator()
            doc.text.delete("1.0","end")
            doc.text.insert("1.0",source.replace(query,replacement))
            doc.text.edit_separator()

    def session_path(self):
        base=Path(os.environ.get("APPDATA") or os.environ.get("XDG_CONFIG_HOME") or Path.home()/".config")
        return base/"NppStudio"/"session.json"

    def restore_session(self):
        # Do not restore developer files or write preferences during a CI smoke.
        import sys
        if "--smoke" in sys.argv:
            self.new('fn main() {\n    print("Hello from N++ Studio")\n}\n')
            return
        try:
            state=json.loads(self.session_path().read_text(encoding="utf-8"))
            if not isinstance(state,dict):return self.new('fn main() {\n    print("Hello from N++ Studio")\n}\n')
            workspace=Path(state.get("workspace",""))
            if workspace.is_dir():self.workspace=workspace
            if state.get("theme")=="Light" and self.theme!="Light":self.switch_theme()
            self.codefont.configure(size=max(9,min(24,int(state.get("size",12)))))
            for filename in state.get("files",[])[:25]:
                path=Path(filename)
                if path.is_file() and path.stat().st_size<=2_000_000:
                    self.open_file(path)
        except (OSError,ValueError,TypeError):
            pass
        if not self.documents():
            self.new('fn main() {\n    print("Hello from N++ Studio")\n}\n')

    def store_session(self):
        path=self.session_path()
        try:
            path.parent.mkdir(parents=True,exist_ok=True)
            temp=path.with_suffix(".tmp")
            temp.write_text(json.dumps({"workspace":str(self.workspace),"theme":self.theme,
                "size":self.codefont.cget("size"),"files":[str(d.path) for d in self.documents() if d.path]},
                ensure_ascii=False),encoding="utf-8")
            temp.replace(path)
        except OSError as exc:
            self.log("Session settings not saved: "+str(exc))

    def close_ide(self):
        if hasattr(self, "lsp_timer"):
            self.after_cancel(self.lsp_timer)
        if self.lsp:
            self.lsp.close()
