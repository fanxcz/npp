"""Asynchronous JSON-RPC transport for the N++ language server."""
from __future__ import annotations

import json
import queue
import subprocess
import threading
from pathlib import Path
from urllib.parse import urlsplit
from urllib.request import url2pathname

MAX_MESSAGE = 16 * 1024 * 1024


def read_message(stream):
    headers = {}
    while True:
        line = stream.readline(4096)
        if not line:
            return None
        if line in (b"\r\n", b"\n"):
            break
        name, sep, value = line.partition(b":")
        if not sep or len(headers) >= 16:
            raise ValueError("Invalid LSP header")
        headers[name.strip().lower()] = value.strip()
    size = int(headers[b"content-length"])
    if not 0 < size <= MAX_MESSAGE:
        raise ValueError("Invalid LSP message size")
    data = stream.read(size)
    if len(data) != size:
        raise EOFError("Truncated LSP message")
    return json.loads(data.decode("utf-8"))


def encode_message(message):
    data = json.dumps(message, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
    if len(data) > MAX_MESSAGE:
        raise ValueError("LSP message too large")
    return f"Content-Length: {len(data)}\r\n\r\n".encode("ascii") + data


def utf16_length(text):
    return len(text.encode("utf-16-le")) // 2


def offset_from_utf16(text, offset):
    units = 0
    for i, char in enumerate(text):
        width = 2 if ord(char) > 0xFFFF else 1
        if units + width > offset:
            return i
        units += width
    return len(text)


def local_path(uri):
    parts = urlsplit(uri)
    if parts.scheme != "file" or parts.netloc not in ("", "localhost"):
        return None
    return Path(url2pathname(parts.path))


class LanguageServer:
    def __init__(self, compiler, root, events):
        self.events = events
        self.outgoing = queue.Queue(maxsize=256)
        self.pending = {}
        self.next_id = 0
        self.closed = False
        self.proc = subprocess.Popen(
            [str(compiler), "lsp"], cwd=root, stdin=subprocess.PIPE,
            stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
        )
        threading.Thread(target=self._reader, daemon=True).start()
        threading.Thread(target=self._writer, daemon=True).start()
        self.request("initialize", {
            "rootUri": Path(root).resolve().as_uri(), "capabilities": {}
        }, lambda _: self.notify("initialized", {}))

    def _send(self, message):
        if self.closed:
            return
        try:
            self.outgoing.put_nowait(encode_message(message))
        except (queue.Full, ValueError):
            self.events.put(("lsp_error", (self, "Language server queue is full")))
            self.close()

    def notify(self, method, params):
        self._send({"jsonrpc": "2.0", "method": method, "params": params})

    def request(self, method, params, callback):
        self.next_id += 1
        self.pending[self.next_id] = callback
        self._send({"jsonrpc": "2.0", "id": self.next_id,
                    "method": method, "params": params})

    def _reader(self):
        try:
            while not self.closed:
                message = read_message(self.proc.stdout)
                if message is None:
                    break
                self.events.put(("lsp", (self, message)))
        except (ValueError, KeyError, EOFError, OSError) as exc:
            self.events.put(("lsp_error", (self, str(exc))))
        finally:
            if not self.closed:
                self.events.put(("lsp_error", (self, "Language server exited")))

    def _writer(self):
        try:
            while not self.closed:
                data = self.outgoing.get()
                if data is None:
                    break
                self.proc.stdin.write(data)
                self.proc.stdin.flush()
        except (OSError, ValueError) as exc:
            if not self.closed:
                self.events.put(("lsp_error", (self, str(exc))))

    def receive(self, message):
        # Called only by the GUI thread.
        if "id" in message and "method" not in message:
            callback = self.pending.pop(message["id"], None)
            if callback and "error" not in message:
                callback(message.get("result"))

    def close(self):
        if self.closed:
            return
        self.closed = True
        self.pending.clear()
        try:
            self.outgoing.put_nowait(None)
        except queue.Full:
            pass
        if self.proc.poll() is None:
            try:
                self.proc.terminate()
            except OSError:
                pass
