"""Exercise the actual N++ server using the Studio transport."""
import queue
import sys
import tempfile
import time
from pathlib import Path
from studio_lsp import LanguageServer

def main():
    compiler=Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as root:
        events=queue.Queue()
        server=LanguageServer(compiler,root,events)
        uri=(Path(root)/"main.npp").resolve().as_uri()
        source="fn helper() {}\nfn main() { helper() }\n"
        (Path(root)/"main.npp").write_text(source,encoding="utf-8")
        results={}
        try:
            server.notify("textDocument/didOpen",{"textDocument":{"uri":uri,"languageId":"npp","version":1,"text":source}})
            server.request("textDocument/definition",{"textDocument":{"uri":uri},"position":{"line":1,"character":14}},lambda r:results.update(definition=r))
            server.request("textDocument/completion",{"textDocument":{"uri":uri},"position":{"line":1,"character":15}},lambda r:results.update(completion=r))
            deadline=time.monotonic()+15
            while len(results)<3 and time.monotonic()<deadline:
                kind,(_,payload)=events.get(timeout=max(.1,deadline-time.monotonic()))
                if kind=="lsp_error":raise RuntimeError(payload)
                if payload.get("method")=="textDocument/publishDiagnostics":
                    results["diagnostics"]=payload["params"]["diagnostics"]
                else:server.receive(payload)
            assert results["diagnostics"]==[],results
            assert results["definition"]["uri"]==uri,results
            assert results["completion"],results
            print("Studio live LSP: PASS")
        finally:server.close()

if __name__=="__main__":main()
