import copy
from pathlib import Path
import tempfile
import sys
import unittest
from firmware_graph import example, validate, simulate, source, export


class GraphTest(unittest.TestCase):
    def test_branches(self):
        model=example()
        self.assertEqual(simulate(model,{13:True})["duration_ms"],303)
        self.assertEqual(simulate(model,{13:False})["duration_ms"],3)
        high=simulate(model,{13:True})["events"]
        low=simulate(model,{13:False})["events"]
        self.assertEqual(sum(e.get("high",False) for e in high),3)
        self.assertFalse(any(e.get("high",False) for e in low))
        code=source(model)
        self.assertIn("gpio_input(13)",code)
        self.assertIn("gpio_read(13)",code)
        self.assertIn("gpio_output(14)",code)

    def test_invalid(self):
        model=example()
        for edit in (
            lambda m:m["edges"].pop(),
            lambda m:m["edges"].append(dict(m["edges"][0])),
            lambda m:m["edges"][4].update(to=3),
            lambda m:m["nodes"][2].update(pin=13),
            lambda m:m["nodes"][3].update(ms=2001),
            lambda m:m.update(cycles=101),
        ):
            bad=copy.deepcopy(model)
            edit(bad)
            with self.assertRaises(ValueError):
                validate(bad)

    def test_export(self):
        with tempfile.TemporaryDirectory() as directory:
            target=Path(directory)/"example"
            export(target,"example",example())
            self.assertTrue((target/"graph.json").exists())
            self.assertEqual((target/"main/main.npp").read_text(),source(example()))
            with self.assertRaises(ValueError):
                export(target,"example",example())


if __name__=="__main__":
    if len(sys.argv)>1:
        compiler=str(Path(sys.argv.pop(1)).resolve())
        from simulator import simulate as compiled_simulate
        with tempfile.TemporaryDirectory() as directory:
            path=Path(directory)/"graph.npp"
            model=example()
            path.write_text(source(model), encoding="utf-8")
            for level in (False,True):
                expected=simulate(model,{13:level})
                events,status=compiled_simulate(compiler,path,500,inputs={13:level})
                assert status==0 and events[-1]["event"]=="complete"
                assert events[-1]["us"]==expected["duration_ms"]*1000
                actual=[(e["us"]//1000,e["pin"],bool(e["value"])) for e in events if e["event"]=="gpio_write"]
                wanted=[(e["ms"],e["pin"],e["high"]) for e in expected["events"] if e["kind"]=="write"]
                assert actual==wanted, (actual,wanted)
    unittest.main()
