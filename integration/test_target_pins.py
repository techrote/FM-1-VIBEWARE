import json
from pathlib import Path
import subprocess
import tempfile
import unittest

from check_target_pins import LEDGERS, SPEECH_PATHS, RETAINED_PATHS, check, effective_pins, speech_pins
from check_target_pins import CORRECTION_LEDGER, CORRECTION_REPLACED, CORRECTION_ADDED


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

    def prepare_correction(self):
        # Include ci.sh in both historical imported and retained inventories.
        old = {item['path']: item for item in self.batches[-1]['preserved_divergent_paths']}
        for path in sorted(CORRECTION_REPLACED):
            if path not in old:
                self.put(path, path + ' original')
                old[path] = self.pin(path, '100644')
            self.batches[-1]['imported'].append(old[path])
        self.put(LEDGERS[-1], json.dumps(self.batches[-1]))
        self.commit()
        self.before = self.git('rev-parse', 'HEAD')
        self.assertEqual(check(self.root, self.before)['mismatches'], [])
        self.correction = dict(schema=1, disposition='Draft/HOLD', correction='ecophon-memory-001', changes=[])
        for path in sorted(CORRECTION_REPLACED | CORRECTION_ADDED):
            self.put(path, path + ' corrected bytes')
            item = self.pin(path, '100644')
            item['previous'] = old[path]['sha'] if path in CORRECTION_REPLACED else None
            self.correction['changes'].append(item)
        self.put(CORRECTION_LEDGER, json.dumps(self.correction))
        self.commit()

    def test_correction_preserves_old_ref_and_pins_new_fixtures(self):
        self.prepare_correction()
        self.assertEqual(check(self.root, self.before)['imported_paths'], 60)
        result = check(self.root, 'HEAD')
        self.assertEqual(result['imported_paths'], 64)
        self.assertEqual(result['mismatches'], [])
        for path in sorted(CORRECTION_REPLACED | CORRECTION_ADDED):
            self.put(path, 'drift')
        self.assertEqual(check(self.root, 'HEAD')['mismatches'], [])
        self.commit()
        self.assertEqual({x['path'] for x in check(self.root, 'HEAD')['mismatches']},
                         CORRECTION_REPLACED | CORRECTION_ADDED)

    def test_correction_missing_fixture_and_mode_drift(self):
        self.prepare_correction()
        path = sorted(CORRECTION_ADDED)[0]
        self.git('rm', path)
        self.commit()
        self.assertIsNone(check(self.root, 'HEAD')['mismatches'][0]['actual'])
        path = sorted(CORRECTION_REPLACED)[0]
        self.git('update-index', '--chmod=+x', path)
        self.git('commit', '-qm', 'mode drift')
        self.assertEqual(len(check(self.root, 'HEAD')['mismatches']), 2)

    def test_correction_refuses_bad_manifest(self):
        self.prepare_correction()
        changes = self.correction['changes']
        replacement = next(x for x in changes if x['previous'] is not None)
        addition = next(x for x in changes if x['previous'] is None)
        invalid = (
            changes[:-1], changes + [changes[0]],
            changes + [dict(changes[0], path='docs/QUALIFICATION.md')],
            [dict(x, previous='0' * 40) if x == replacement else x for x in changes],
            [dict(x, sha=x['previous']) if x == replacement else x for x in changes],
            [dict(x, mode='100755') if x == replacement else x for x in changes],
            [dict(x, previous='0' * 40) if x == addition else x for x in changes],
            [dict(x, mode='100755') if x == addition else x for x in changes],
            [dict(x, sha='invalid') if x == addition else x for x in changes],
        )
        for i, entries in enumerate(invalid):
            with self.subTest(case=i):
                self.put(CORRECTION_LEDGER, json.dumps(dict(self.correction, changes=entries)))
                self.commit()
                with self.assertRaises(ValueError):
                    check(self.root, 'HEAD')

    def test_correction_does_not_mask_historical_speech_conflict(self):
        self.prepare_correction()
        item = next(x for x in self.batches[-1]['imported'] if x['path'] == 'platform/emulator/ci.sh')
        self.batches[-1]['imported'] = [dict(x, sha='0' * 40) if x == item else x
                                       for x in self.batches[-1]['imported']]
        self.put(LEDGERS[-1], json.dumps(self.batches[-1]))
        self.commit()
        with self.assertRaisesRegex(ValueError, 'Conflicting ledger pin'):
            check(self.root, 'HEAD')

    def test_correction_refuses_missing_ledger(self):
        self.prepare_correction()
        self.git('rm', CORRECTION_LEDGER)
        self.commit()
        with self.assertRaisesRegex(ValueError, 'without correction ledger'):
            check(self.root, 'HEAD')

    def test_correction_refuses_executable_ledger(self):
        self.prepare_correction()
        self.git('update-index', '--chmod=+x', CORRECTION_LEDGER)
        self.git('commit', '-qm', 'mode drift')
        with self.assertRaisesRegex(ValueError, 'non-executable blob'):
            check(self.root, 'HEAD')


    def prepare_runtime(self):
        from check_target_pins import RUNTIME_REPLACED, RUNTIME_ADDED, RUNTIME_BASE, RUNTIME_DONOR
        self.prepare_correction()
        historical = dict(paths=[], preserved_other_relevant=[])
        entries = []
        for path in sorted(RUNTIME_REPLACED | RUNTIME_ADDED):
            before = None
            if path in RUNTIME_REPLACED:
                before = self.pin(path, '100644')
                before.pop('path')
            self.put(path, path + ' runtime bytes')
            after = self.pin(path, '100644')
            after.pop('path')
            entries.append(dict(path=path, before=before, after=after))
        from check_target_pins import PAIR_LEDGER, RUNTIME_LEDGER
        for item in [x for x in entries if x['path'] in RUNTIME_REPLACED] + [
                x for x in entries if x['path'] in RUNTIME_ADDED and x['path'] != PAIR_LEDGER][:8]:
            historical['paths'].append(dict(item))
        for path in sorted(RETAINED_PATHS)[:7]:
            pin = self.pin(path, '100644')
            historical['preserved_other_relevant'].append(dict(path=path, baseline=pin))
        self.put(PAIR_LEDGER, json.dumps(historical))
        for item in entries:
            if item['path'] == PAIR_LEDGER:
                item['after'] = self.pin(PAIR_LEDGER, '100644')
                item['after'].pop('path')
        self.runtime = dict(schema=1, disposition='Draft/HOLD', correction='population-runtime-001',
                            base=RUNTIME_BASE, donor=RUNTIME_DONOR, changes=entries)
        self.put(RUNTIME_LEDGER, json.dumps(self.runtime))
        self.commit()

    def test_runtime_projection_and_drift(self):
        from check_target_pins import RUNTIME_ADDED, RUNTIME_REPLACED
        self.prepare_runtime()
        self.assertEqual(check(self.root, 'HEAD')['mismatches'], [])
        for path in RUNTIME_ADDED | RUNTIME_REPLACED:
            self.put(path, 'drift')
        self.commit()
        # The historical pair receipt must remain parseable as well as pinned.
        with self.assertRaises(ValueError):
            check(self.root, 'HEAD')

    def test_runtime_missing_ledger_refused(self):
        from check_target_pins import RUNTIME_LEDGER
        self.prepare_runtime()
        self.git('rm', RUNTIME_LEDGER)
        self.commit()
        with self.assertRaisesRegex(ValueError, 'without runtime ledger'):
            check(self.root, 'HEAD')

    def test_runtime_bad_inventory_refused(self):
        from check_target_pins import RUNTIME_LEDGER
        self.prepare_runtime()
        entries = self.runtime['changes']
        for invalid in (entries[:-1], entries + [entries[0]],
                        entries + [dict(entries[0], path='docs/QUALIFICATION.md')]):
            self.put(RUNTIME_LEDGER, json.dumps(dict(self.runtime, changes=invalid)))
            self.commit()
            with self.assertRaises(ValueError):
                check(self.root, 'HEAD')

    def test_runtime_predecessor_refused(self):
        from check_target_pins import RUNTIME_LEDGER
        self.prepare_runtime()
        entries = [dict(x, before=dict(x['before'], sha='0' * 40)) if x['before'] else x
                   for x in self.runtime['changes']]
        self.put(RUNTIME_LEDGER, json.dumps(dict(self.runtime, changes=entries)))
        self.commit()
        with self.assertRaisesRegex(ValueError, 'Runtime predecessor mismatch'):
            check(self.root, 'HEAD')


if __name__ == '__main__':
    unittest.main()
