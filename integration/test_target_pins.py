import json
from pathlib import Path
import subprocess
import tempfile
import unittest

from check_target_pins import LEDGERS, check, effective_pins


class TargetPins(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.git('init', '-q')
        self.git('config', 'user.email', 'fixture@example.invalid')
        self.git('config', 'user.name', 'Fixture')
        self.put('platform/a.c', 'old')
        self.put('platform/b.sh', 'unchanged')
        self.git('add', '.')
        self.git('update-index', '--chmod=+x', 'platform/b.sh')
        a = self.pin('platform/a.c', '100644')
        b = self.pin('platform/b.sh', '100755')
        self.put('platform/a.c', 'new')
        a2 = self.pin('platform/a.c', '100644')
        self.put('platform/a.c', 'newest')
        a3 = self.pin('platform/a.c', '100644')
        self.put('platform/c.h', 'new import')
        c = self.pin('platform/c.h', '100644')
        self.put('platform/a.c', 'final')
        a4 = self.pin('platform/a.c', '100644')
        self.put('platform/a.c', 'pattern editor')
        a5 = self.pin('platform/a.c', '100644')
        self.put('platform/a.c', 'ordered companion')
        a6 = self.pin('platform/a.c', '100644')
        self.put('platform/a.c', 'four-target convergence')
        a7 = self.pin('platform/a.c', '100644')
        self.batches = [self.batch([a, b]), self.batch([a2]), self.batch([a3, c]), self.batch([a3]), self.batch([a4]), self.batch([a5]), self.batch([a6]), self.batch([a7])]
        self.assertEqual(len(LEDGERS), len(self.batches))
        for path, data in zip(LEDGERS, self.batches):
            self.put(path, json.dumps(data))
        self.commit()

    def git(self, *args):
        return subprocess.check_output(['git', '-C', str(self.root), *args]).decode().strip()

    def put(self, path, data):
        file = self.root / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(data, encoding='utf-8')

    def pin(self, path, mode):
        return dict(path=path, mode=mode, sha=self.git('hash-object', path))

    def batch(self, imported):
        return dict(schema=1, disposition='Draft/HOLD', imported=imported)

    def commit(self):
        self.git('add', '.')
        self.git('update-index', '--chmod=+x', 'platform/b.sh')
        self.git('commit', '-qm', 'fixture')

    def test_latest_import_wins_and_worktree_is_not_authority(self):
        self.put('platform/a.c', 'uncommitted')
        result = check(self.root, 'HEAD')
        self.assertEqual(result['imported_paths'], 3)
        self.assertEqual(result['mismatches'], [])

    def test_committed_blob_drift(self):
        self.put('platform/a.c', 'drift')
        self.commit()
        self.assertEqual([x['path'] for x in check(self.root, 'HEAD')['mismatches']], ['platform/a.c'])

    def test_mode_drift(self):
        self.git('update-index', '--chmod=-x', 'platform/b.sh')
        self.git('commit', '-qm', 'mode drift')
        self.assertEqual([x['path'] for x in check(self.root, 'HEAD')['mismatches']], ['platform/b.sh'])

    def test_missing_import(self):
        self.git('rm', 'platform/a.c')
        self.commit()
        self.assertIsNone(check(self.root, 'HEAD')['mismatches'][0]['actual'])

    def test_duplicate_refused(self):
        a = self.batches[0]['imported'][0]
        with self.assertRaises(ValueError):
            effective_pins([self.batch([a, a])])

    def test_outside_scope_refused(self):
        for path in ('platform/../secret', '/platform/a', 'integration/a', 'platform//a'):
            with self.subTest(path=path), self.assertRaises(ValueError):
                effective_pins([self.batch([dict(self.batches[0]['imported'][0], path=path)])])


if __name__ == '__main__':
    unittest.main()
