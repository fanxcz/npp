import tempfile
from pathlib import Path
import sys
import unittest
from visual_builder import generate


class BuilderTest(unittest.TestCase):
    def test_source(self):
        code = generate(4, 100, 200, 3, True)
        self.assertIn("while i < 3", code)
        self.assertIn("tasks_sleep(100)", code)
        self.assertIn("tasks_sleep(200)", code)
        self.assertIn("watchdog_feed()", code)
        self.assertNotIn("watchdog", generate(4, 1, 1, 1, False))

    def test_limits(self):
        for args in [(0,1,1,1,False), (4,0,1,1,False), (4,1,2001,1,False), (4,1,1,101,False)]:
            with self.assertRaises(ValueError):
                generate(*args)


if __name__ == "__main__":
    if len(sys.argv) > 1:
        compiler = str(Path(sys.argv.pop(1)).resolve())
        from simulator import simulate
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "generated.npp"
            path.write_text(generate(4,100,200,3,True), encoding="utf-8")
            events, status = simulate(compiler, path, 100)
            assert status == 0
            assert events[-1]["event"] == "complete"
            assert events[-1]["us"] == 900000
            assert [e["value"] for e in events if e["event"] == "gpio_write"] == [1,0,1,0,1,0,0]
    unittest.main()
