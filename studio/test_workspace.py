import unittest
from unittest.mock import Mock
from pathlib import Path
from studio_workspace import Workspace, pairs


class WorkspaceTests(unittest.TestCase):
    def test_pairs(self):
        source = '{ "}" /* } */ ([]) // }\n}'
        self.assertEqual(pairs(source)[0], len(source)-1)
        self.assertEqual(len(pairs(source)), 6)

    def test_build_only(self):
        app = Mock()
        app.sdk = Path('native')
        app.doc.return_value.path = Path('source.npp')
        app.doc.return_value.dirty = False
        app.chip.get.return_value = 'esp32h2'
        Workspace.build_ram(app)
        app.launch.assert_not_called()
        app.chip.get.return_value = 'esp32c3'
        Workspace.build_ram(app)
        self.assertIn('esp32c3', app.launch.call_args.args[0])
        app.chip.get.return_value = 'esp32s3'
        app.locate.return_value = 'npp'
        Workspace.build_ram(app)
        args = app.launch.call_args.args[0]
        self.assertEqual(args[1:], [Path('native/native.py'), '--compiler', 'npp',
                                   '--out', Path('build/s3'), Path('source.npp')])


if __name__ == '__main__':
    unittest.main()
