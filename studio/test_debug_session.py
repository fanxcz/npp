import time
from pathlib import Path
from types import SimpleNamespace
from studio import Studio, find_compiler
from studio_debug import Debugger

app = Studio()
path = Path(__file__).resolve().with_name('debug_demo.npp')
win = Debugger(app, find_compiler(), path, path.read_text())
app.update()
def wait_until(condition):
    limit = time.monotonic() + 5
    while not condition():
        app.update()
        time.sleep(.01)
        assert time.monotonic() < limit, win.status.cget('text')

try:
    x,y,w,h = win.code.bbox('3.0')
    win.toggle(SimpleNamespace(x=x+1,y=y+1))
    assert win.points == {3}
    win.start()
    wait_until(lambda: win.paused)
    assert win.status.cget('text').endswith('line 2')
    win.resume('continue')
    wait_until(lambda: win.paused)
    assert 'count = 7' in win.values.get(0,'end')
    win.resume('step')
    wait_until(lambda: win.paused)
    assert 'total = 12' in win.values.get(0,'end')
    win.resume('continue')
    wait_until(lambda: win.proc is None)
    assert '12' in win.output.get('1.0','end')
    win.start()
    wait_until(lambda: win.paused)
    win.stop()
    wait_until(lambda: win.proc is None)
    print('Debugger GUI PASS')
finally:
    app.destroy()
