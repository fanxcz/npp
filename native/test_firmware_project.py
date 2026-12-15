import json
from pathlib import Path
import sys
import tempfile
import unittest
from firmware_project import export_project, source

MODEL = {"schema":1,"pins":[13,14],"cycles":2,"watchdog":True,
         "steps":[{"op":"write","pin":13,"high":True},{"op":"delay","ms":50},
                  {"op":"write","pin":13,"high":False},{"op":"write","pin":14,"high":True},
                  {"op":"delay","ms":950},{"op":"write","pin":14,"high":False}]}


class ProjectTest(unittest.TestCase):
    def test_project(self):
        with tempfile.TemporaryDirectory() as directory:
            path=Path(directory)/"example"
            export_project(path,"example",MODEL)
            self.assertEqual(json.loads((path/"program.json").read_text()),MODEL)
            self.assertIn("project(example)",(path/"CMakeLists.txt").read_text())
            self.assertIn("$"+"{NPP_IDF_SDK}",(path/"main/CMakeLists.txt").read_text())
            self.assertEqual((path/"main/main.npp").read_text(),source(MODEL))
            with self.assertRaises(ValueError):
                export_project(path,"example",MODEL)

    def test_limits(self):
        for model in (dict(MODEL,pins=[13,13]),dict(MODEL,cycles=0),
                      dict(MODEL,steps=[{"op":"write","pin":15,"high":True}]),
                      dict(MODEL,steps=[{"op":"delay","ms":2001}])):
            with self.assertRaises(ValueError):
                source(model)


if __name__ == "__main__":
    if len(sys.argv)>1:
        compiler=str(Path(sys.argv.pop(1)).resolve())
        from simulator import simulate
        with tempfile.TemporaryDirectory() as directory:
            path=export_project(Path(directory)/"demo","demo",MODEL)
            events,status=simulate(compiler,path/"main/main.npp",200)
            assert status==0 and events[-1]["event"]=="complete"
            assert events[-1]["us"]==2000000
    unittest.main()
