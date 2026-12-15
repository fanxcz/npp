import unittest
from sequence_editor import timing, pulse_model


class TimelineTest(unittest.TestCase):
    def test_pulse(self):
        model=pulse_model()
        segments,total=timing(model)
        self.assertEqual(total,1000)
        self.assertEqual(segments,[(0,50,{13:True}),(50,1000,{13:False})])

    def test_independent_gpio(self):
        model={"schema":1,"pins":[13,14],"cycles":2,"watchdog":False,
               "steps":[{"op":"write","pin":13,"high":True},{"op":"delay","ms":50},
                        {"op":"write","pin":14,"high":True},{"op":"delay","ms":100},
                        {"op":"write","pin":13,"high":False},{"op":"delay","ms":25}]}
        segments,total=timing(model)
        self.assertEqual(total,175)
        self.assertEqual([x[2] for x in segments],[{13:True,14:False},{13:True,14:True},{13:False,14:True}])
        model["steps"].append({"op":"write","pin":15,"high":True})
        with self.assertRaises(ValueError):timing(model)


if __name__=="__main__":
    unittest.main()
