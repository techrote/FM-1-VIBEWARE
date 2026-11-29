"""Offline menu and delegation checks; no native audio execution."""
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import Mock, patch

import audition as a


class MenuTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix='private audition with spaces ')
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.write = Mock()
        self.run = Mock(return_value=subprocess.CompletedProcess([], 0))

    def invoke(self, answers, *flags):
        return a.main(['--directory', str(self.root), *flags],
                      read=Mock(side_effect=answers), write=self.write, run=self.run)

    def test_each_selection(self):
        for i, name in enumerate(a.collection.PINS, 1):
            with self.subTest(name=name):
                self.assertEqual(self.invoke([str(i)]), 0)
                cmd = self.run.call_args.args[0]
                self.assertEqual(cmd[2:], ['launch', str(self.root.resolve()), '--instrument', name])
                self.assertEqual(Path(cmd[1]), a.HERE / 'collection.py')

    def test_invalid_then_named_probe(self):
        self.assertEqual(self.invoke(['999', ' ; & ', ' Grimoire '], '--probe'), 0)
        self.assertEqual(self.run.call_args.args[0][2:], ['probe', str(self.root.resolve()), '--instrument', 'grimoire'])
        self.run.assert_called_once()

    def test_quit(self):
        self.assertEqual(self.invoke(['Q']), 0)
        self.run.assert_not_called()

    def test_eof_and_interrupt(self):
        for error in (EOFError(), KeyboardInterrupt()):
            self.assertEqual(self.invoke([error]), 0)
        self.run.assert_not_called()

    def test_missing_collection(self):
        self.root /= 'missing'
        self.assertEqual(self.invoke(['1']), 2)
        self.run.assert_not_called()

    def test_prepare_receipt_is_exact_utf8_lf(self):
        archives = self.root / 'archives'
        archives.mkdir()
        for name in a.collection.PINS:
            (archives / (name + '.zip')).write_bytes(b'fixture')
        receipt = {'schema': 1, 'kind': 'private-native-audition'}
        out = self.root / 'prepared'
        with patch.object(a.collection, 'verify_archives', return_value=receipt):
            self.assertEqual(a.collection.prepare(archives, out), receipt)
        self.assertEqual((out / 'collection.json').read_bytes(),
                         b'{\n  "schema": 1,\n  "kind": "private-native-audition"\n}\n')

    def test_child_failure_propagates(self):
        self.run.return_value = subprocess.CompletedProcess([], 9)
        self.assertEqual(self.invoke(['1']), 9)


if __name__ == '__main__':
    unittest.main()
