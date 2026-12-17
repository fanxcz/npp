import unittest
from studio_insights import parse_memory, validate

SAMPLE = 'NPP_MEM {"RAM":[50,100],"PSRAM":[0,0],"Flash":[12,30]}'


class InsightsTests(unittest.TestCase):
    def test_sample(self):
        self.assertEqual(parse_memory(SAMPLE)['RAM'], [50,100])

    def test_invalid(self):
        for line in ['hello', 'NPP_MEM {}', SAMPLE.replace('50','101'),
                     SAMPLE.replace('50','false'), SAMPLE.replace('50','-1')]:
            self.assertIsNone(parse_memory(line))

    def test_panel(self):
        item = dict(x=480, y=336, label='Play')
        self.assertEqual(validate([item]), [item])
        for bad in [dict(item,x=481), dict(item,label=''),dict(item,command='unknown')]:
            with self.assertRaises(ValueError):
                validate([bad])


if __name__ == '__main__':
    unittest.main()
