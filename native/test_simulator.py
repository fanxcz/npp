from pathlib import Path
import sys
import tempfile
from simulator import simulate

root = Path(__file__).resolve().parent
events, status = simulate(str(Path(sys.argv[1]).resolve()), root / "simulate_demo.npp", 100)
assert status == 0
assert [e["value"] for e in events if e["event"] == "gpio_write"] == [1, 0, 1, 0]
assert [e["value"] for e in events if e["event"] == "irq_count"] == [2]
assert events[-1]["event"] == "complete" and events[-1]["us"] == 400000
events, status = simulate(str(Path(sys.argv[1]).resolve()), root / "simulate_demo.npp", 2)
assert status == 0 and events[-1]["event"] == "step_limit"
with tempfile.TemporaryDirectory() as directory:
    path = Path(directory) / "watchdog.npp"
    path.write_text("import std.tasks\nimport std.watchdog\nfn run() {\n    watchdog_subscribe()\n    tasks_sleep(5000)\n}\n")
    events, status = simulate(str(Path(sys.argv[1]).resolve()), path, 100)
    assert status != 0 and events[-1]["event"] == "watchdog_timeout"
print("PASS: virtual GPIO transitions, IRQ counters, time, watchdog and step limit")
