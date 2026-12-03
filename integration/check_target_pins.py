"""Verify the effective target import ledger in a committed Git tree, not the worktree."""
import argparse
import json
import re
import subprocess
from pathlib import PurePosixPath


SHA = re.compile(r'[0-9a-f]{40}\Z')
LEDGERS = ('integration/target-batch-002.json', 'integration/target-batch-003.json',
           'integration/target-batch-009.json', 'integration/target-batch-011.json',
           'integration/target-batch-012.json', 'integration/target-batch-013.json',
           'integration/target-batch-015.json', 'integration/target-batch-021.json',
           'integration/target-batch-proposed.json',
           'integration/target-batch-speech-proposed.json')


# The speech ledger records more than its six shared target imports. All
# 39 imported and 16 explicitly retained paths are part of this frozen proposal.
SPEECH_PATHS = frozenset("""
.github/workflows/tts-four-instrument-collection.yml
.github/workflows/tts-instruments.yml
.github/workflows/tts-population-003.yml
.github/workflows/tts-target.yml
companion/tts/population-proposal.json
companion/tts/profile.json
instruments/chimeravox/fm1_app.c
instruments/glossolalia/README.md
instruments/glossolalia/audition.c
instruments/glossolalia/fm1_app.c
instruments/glossolalia/gloss.c
instruments/glossolalia/gloss.h
instruments/glossolalia/profile.json
instruments/semantic_herald/fm1_app.c
instruments/tts_population/fm1_app.h
instruments/tts_population/population.c
instruments/tts_population/population.h
instruments/voxform/PROVENANCE.md
instruments/voxform/README.md
instruments/voxform/audition.c
instruments/voxform/fm1_app.c
instruments/voxform/profile.json
instruments/voxform/voxform.c
instruments/voxform/voxform.h
platform/companion/cyd_endpoint.c
platform/companion/cyd_endpoint.h
qualification/TTS-INSTRUMENTS-002.md
qualification/TTS-INSTRUMENTS-003.md
qualification/analyze_tts_target.py
qualification/tts_collection/README.md
qualification/tts_collection/collection.py
qualification/tts_collection/launch.cmd
qualification/tts_common_corpus.c
qualification/tts_cydaux_contract.cpp
qualification/tts_native.py
qualification/tts_population.c
qualification/tts_population_target.sh
qualification/tts_target.sh
qualification/tts_usb_harness.rs
""".split())
RETAINED_PATHS = frozenset("""
.github/workflows/cydaux-endpoint.yml
.github/workflows/platform-emulator.yml
AGENTS.md
README.md
docs/ARCHITECTURE.md
docs/QUALIFICATION.md
docs/WORKERS.md
platform/companion/ci.sh
platform/companion/grimoire_app.c
platform/companion/grimoire_control.h
platform/companion/test_grimoire_endpoint.c
platform/companion/usb_harness.rs
platform/emulator/README.md
platform/emulator/ci.sh
platform/emulator/grimoire_app.c
platform/emulator/include/string.h
""".split())


def speech_pins(batch, existing):
    pins = dict(existing)
    for field, allowed in (('speech_sources', SPEECH_PATHS),
                           ('preserved_divergent_paths', RETAINED_PATHS)):
        seen = set()
        for item in batch[field]:
            path, mode, sha = (item[k] for k in ('path', 'mode', 'sha'))
            if (not isinstance(path, str) or path not in allowed or path in seen
                    or mode not in ('100644', '100755')
                    or not isinstance(sha, str) or not SHA.fullmatch(sha)):
                raise ValueError(f'Invalid or duplicate {field} pin: {path!r}')
            expected = (mode, sha)
            if path in pins and pins[path] != expected:
                raise ValueError(f'Conflicting ledger pin: {path}')
            seen.add(path)
            pins[path] = expected
        if seen != allowed:
            raise ValueError(f'Incomplete {field} inventory')
    return pins


def git(repo, *args):
    return subprocess.check_output(['git', '-C', str(repo), *args])


def effective_pins(batches):
    pins = {}
    for batch in batches:
        if batch['schema'] != 1 or batch['disposition'] != 'Draft/HOLD':
            raise ValueError('Unexpected ledger schema or disposition')
        seen = set()
        for item in batch['imported']:
            path, mode, sha = (item[k] for k in ('path', 'mode', 'sha'))
            if (not isinstance(path, str) or not path or '\\' in path
                    or str(PurePosixPath(path)) != path or '..' in PurePosixPath(path).parts
                    or not path.startswith(('platform/', '.github/workflows/'))
                    or mode not in ('100644', '100755') or not SHA.fullmatch(sha)
                    or path in seen):
                raise ValueError(f'Invalid or duplicate imported pin: {path!r}')
            seen.add(path)
            pins[path] = (mode, sha)
    return pins


# This one correction supersedes three previously committed pins only after
# the complete historical speech/retained inventory has been validated.
CORRECTION_LEDGER = 'integration/target-correction-ecophon-memory-001.json'
CORRECTION_REPLACED = frozenset((
    'platform/emulator/ci.sh', 'platform/emulator/ci_windows.py',
    'platform/emulator/ecophon_app.c',
))
CORRECTION_ADDED = frozenset(
    f'platform/emulator/tests/{fixture}/{name}'
    for fixture in ('eco_full_producer', 'eco_held_producer')
    for name in ('platform.c', 'test_producer.c')
)


def correction_pins(batch, existing):
    if (batch['schema'] != 1 or batch['disposition'] != 'Draft/HOLD'
            or batch['correction'] != 'ecophon-memory-001'):
        raise ValueError('Unexpected correction ledger schema or disposition')
    pins = dict(existing)
    seen = set()
    for item in batch['changes']:
        path, mode, sha, previous = (item[k] for k in ('path', 'mode', 'sha', 'previous'))
        if (not isinstance(path, str) or path not in CORRECTION_REPLACED | CORRECTION_ADDED
                or path in seen or mode not in ('100644', '100755')
                or not isinstance(sha, str) or not SHA.fullmatch(sha)):
            raise ValueError(f'Invalid or duplicate correction pin: {path!r}')
        if path in CORRECTION_REPLACED:
            if (not isinstance(previous, str) or not SHA.fullmatch(previous)
                    or pins.get(path) != (mode, previous) or previous == sha):
                raise ValueError(f'Correction predecessor mismatch: {path}')
        elif previous is not None or path in pins or mode != '100644':
            raise ValueError(f'Correction addition conflicts: {path}')
        seen.add(path)
        pins[path] = (mode, sha)
    if seen != CORRECTION_REPLACED | CORRECTION_ADDED:
        raise ValueError('Incomplete correction inventory')
    return pins



# Ordered population projection. Historical pair receipt is immutable, not
# a current runtime pin list. Its original predecessor and retained identities
# are checked before the newer, complete runtime projection is applied.
RUNTIME_LEDGER = 'integration/target-correction-population-runtime-001.json'
PAIR_LEDGER = 'integration/population-pair-001/pins.json'
RUNTIME_BASE = '0347a7e61ad424672f33a93ca3861db13e8db7fe'
RUNTIME_DONOR = '2606d0d940827048c85ded729bb8f9c153074db3'
RUNTIME_REPLACED = frozenset((
    'instruments/tts_population/fm1_app.h',
    'platform/companion/cyd_endpoint.c',
    'platform/companion/cyd_endpoint.h',
    'qualification/tts_population_target.sh',
))
RUNTIME_ADDED = frozenset((
    '.github/workflows/population-endpoint.yml',
    'integration/population-pair-001/pins.json',
    'platform/companion/POPULATION-ENDPOINT-001.md',
    'platform/companion/population_endpoint.h',
    'platform/companion/population_origin.h',
    'platform/companion/population_receipt.h',
    'platform/companion/population_wire.h',
    'platform/companion/test_lifecycle.c',
    'qualification/population_endpoint.c',
    'qualification/population_origin.py',
    'qualification/population_session_history.c',
    'qualification/tts_population_usb.rs',
))


def runtime_identity(item):
    if (not isinstance(item, dict) or item.get('mode') not in ('100644', '100755')
            or not isinstance(item.get('sha'), str) or not SHA.fullmatch(item['sha'])):
        raise ValueError('Invalid runtime mode/blob identity')
    return item['mode'], item['sha']


def runtime_pins(batch, existing, historical):
    if (batch['schema'] != 1 or batch['disposition'] != 'Draft/HOLD'
            or batch['correction'] != 'population-runtime-001'
            or batch['base'] != RUNTIME_BASE or batch['donor'] != RUNTIME_DONOR):
        raise ValueError('Unexpected runtime ledger identity')
    pins = dict(existing)
    seen = set()
    for item in batch['changes']:
        path = item['path']
        if path not in RUNTIME_REPLACED | RUNTIME_ADDED or path in seen:
            raise ValueError(f'Invalid or duplicate runtime path: {path}')
        before = item['before']
        after = runtime_identity(item['after'])
        if path in RUNTIME_REPLACED:
            if (runtime_identity(before) != pins.get(path)
                    or runtime_identity(before) == after):
                raise ValueError(f'Runtime predecessor mismatch: {path}')
        elif before is not None or path in pins:
            raise ValueError(f'Runtime addition conflicts: {path}')
        if after[0] != '100644':
            raise ValueError(f'Runtime mode mismatch: {path}')
        seen.add(path)
        pins[path] = after
    if seen != RUNTIME_REPLACED | RUNTIME_ADDED:
        raise ValueError('Incomplete runtime inventory')
    # The historical receipt retains the original scope (12 paths, seven
    # retained baseline identities); its exact blob is pinned above.
    pair_paths = set()
    for item in historical['paths']:
        path = item['path']
        before = item['before']
        if (path not in seen or path in pair_paths
                or (runtime_identity(before) if before is not None else None) != existing.get(path)):
            raise ValueError(f'Historical pair predecessor mismatch: {path}')
        runtime_identity(item['after'])
        pair_paths.add(path)
    retained = set()
    for item in historical['preserved_other_relevant']:
        path = item['path']
        if (path in retained or path in seen
                or runtime_identity(item['baseline']) != existing.get(path)):
            raise ValueError(f'Historical pair retained mismatch: {path}')
        retained.add(path)
    if len(pair_paths) != 12 or len(retained) != 7:
        raise ValueError('Incomplete historical pair inventory')
    return pins


def check(repo, ref):
    commit = git(repo, 'rev-parse', '--verify', ref + '^{commit}').decode().strip()
    batches = [json.loads(git(repo, 'show', f'{commit}:{path}')) for path in LEDGERS]
    pins = effective_pins(batches)
    if not pins:
        raise ValueError('Empty effective target inventory')
    pins = speech_pins(batches[-1], pins)
    actual = {}
    for entry in git(repo, 'ls-tree', '-r', '-z', commit).split(b'\0'):
        if not entry:
            continue
        metadata, path = entry.split(b'\t', 1)
        mode, kind, sha = metadata.decode('ascii').split()
        actual[path.decode('utf-8')] = (mode, sha) if kind == 'blob' else None
    if CORRECTION_LEDGER in actual:
        entry = actual[CORRECTION_LEDGER]
        if entry is None or entry[0] != '100644':
            raise ValueError('Correction ledger must be a regular non-executable blob')
        pins = correction_pins(json.loads(git(repo, 'show', f'{commit}:{CORRECTION_LEDGER}')), pins)
    elif CORRECTION_ADDED.intersection(actual):
        raise ValueError('Correction fixtures present without correction ledger')
    if RUNTIME_LEDGER in actual:
        if CORRECTION_LEDGER not in actual:
            raise ValueError('Runtime requires preceding Ecophon correction')
        for path in (RUNTIME_LEDGER, PAIR_LEDGER):
            entry = actual.get(path)
            if entry is None or entry[0] != '100644':
                raise ValueError(f'Runtime ledger must be a regular non-executable blob: {path}')
        pins = runtime_pins(
            json.loads(git(repo, 'show', f'{commit}:{RUNTIME_LEDGER}')), pins,
            json.loads(git(repo, 'show', f'{commit}:{PAIR_LEDGER}')))
    elif RUNTIME_ADDED.intersection(actual):
        raise ValueError('Runtime sources present without runtime ledger')
    mismatches = [dict(path=path, expected=expected, actual=actual.get(path))
                  for path, expected in sorted(pins.items()) if actual.get(path) != expected]
    # Explicitly scoped: ledger paths only; not an exhaustive tree or execution gate.
    return dict(commit=commit, imported_paths=len(pins), mismatches=mismatches,
                scope='ledger imported and explicitly retained Git blobs and modes only')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--repo', default='.')
    parser.add_argument('--ref', default='HEAD')
    args = parser.parse_args()
    result = check(args.repo, args.ref)
    print(json.dumps(result, indent=2))
    return int(bool(result['mismatches']))


if __name__ == '__main__':
    raise SystemExit(main())
