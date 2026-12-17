import unittest
from main_release_gate import REQUIRED, verified_runs

class MainReleaseGateTest(unittest.TestCase):
    def runs(self):
        return [dict(name=name, head_sha="abc", head_branch="main", event="push", id=index+1, status="completed",
                     conclusion="success") for index, name in enumerate(REQUIRED)]

    def test_exact_complete(self):
        self.assertEqual(len(verified_runs(self.runs(), "abc")), len(REQUIRED))
        with self.assertRaises(ValueError):
            verified_runs(self.runs(), "other")
        with self.assertRaises(ValueError):
            verified_runs(self.runs()[:-1], "abc")

    def test_newest_failure_is_not_hidden(self):
        runs = self.runs()
        runs.append(dict(name=REQUIRED[0], head_sha="abc", head_branch="main", event="push", id=100,
                         status="completed", conclusion="failure"))
        with self.assertRaises(ValueError):
            verified_runs(runs, "abc")
        runs[-1]["status"] = "queued"
        with self.assertRaises(ValueError):
            verified_runs(runs, "abc")

    def test_tag_cannot_block_or_replace_main(self):
        runs = self.runs()
        runs.append(dict(runs[0], head_branch="lab-3d-1", id=100, conclusion="failure"))
        self.assertEqual(verified_runs(runs, "abc")[REQUIRED[0]], 1)
        runs[-1]["conclusion"] = "success"
        with self.assertRaises(ValueError):
            verified_runs(runs[1:], "abc")

if __name__ == "__main__":
    unittest.main()
