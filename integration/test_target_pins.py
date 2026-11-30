import json
from pathlib import Path
import subprocess
import tempfile
import unittest

from check_target_pins import LEDGERS, SPEECH_PATHS, RETAINED_PATHS, check, effective_pins, speech_pins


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
        self.put('platform/a.c', 'relative encoder and material memory successor')
        a8 = self.pin('platform/a.c', '100644')
        self.put('platform/a.c', 'speech endpoint successor')
        a9 = self.pin('platform/a.c', '100644')
        self.batches = [self.batch([a, b]), self.batch([a2]), self.batch([a3, c]), self.batch([a3]), self.batch([a4]), self.batch([a5]), self.batch([a6]), self.batch([a7]), self.batch([a8]), self.batch([a9])]
        for field, paths in (('speech_sources', SPEECH_PATHS),
                             ('preserved_divergent_paths', RETAINED_PATHS)):
            self.batches[-1][field] = []
            for path in sorted(paths):
                self.put(path, path + ' frozen bytes')
                self.batches[-1][field].append(self.pin(path, '100644'))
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
        self.assertEqual(result['imported_paths'], 58)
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


    def test_speech_core_drift(self):
        path = 'instruments/voxform/voxform.c'
        self.put(path, 'changed speech core')
        self.commit()
        self.assertEqual([x['path'] for x in check(self.root, 'HEAD')['mismatches']], [path])

    def test_retained_policy_drift(self):
        path = 'docs/QUALIFICATION.md'
        self.put(path, 'changed policy')
        self.commit()
        self.assertEqual([x['path'] for x in check(self.root, 'HEAD')['mismatches']], [path])

    def test_speech_pin_inventory_missing_duplicate_or_outside(self):
        batch = self.batches[-1]
        pins = batch['speech_sources']
        for invalid in (pins[1:], pins + [pins[0]],
                        pins[:-1] + [dict(pins[-1], path='instruments/other.c')]):
            with self.subTest(invalid=len(invalid)), self.assertRaises(ValueError):
                speech_pins(dict(batch, speech_sources=invalid), {})

    def test_retained_inventory_missing(self):
        batch = self.batches[-1]
        with self.assertRaises(ValueError):
            speech_pins(dict(batch, preserved_divergent_paths=[]), {})

    def test_shared_pin_conflict(self):
        batch = self.batches[-1]
        item = next(x for x in batch['speech_sources'] if x['path'] == 'platform/companion/cyd_endpoint.c')
        with self.assertRaises(ValueError):
            speech_pins(batch, {item['path']: ('100644', '0' * 40)})
        matching = speech_pins(batch, {item['path']: (item['mode'], item['sha'])})
        self.assertEqual(len(matching), 55)

if __name__ == '__main__':
    unittest.main()
