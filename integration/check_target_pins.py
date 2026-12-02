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
           'integration/target-batch-015.json', 'integration/target-batch-021.json')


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


def check(repo, ref):
    commit = git(repo, 'rev-parse', '--verify', ref + '^{commit}').decode().strip()
    batches = [json.loads(git(repo, 'show', f'{commit}:{path}')) for path in LEDGERS]
    pins = effective_pins(batches)
    if not pins:
        raise ValueError('Empty effective target inventory')
    actual = {}
    for entry in git(repo, 'ls-tree', '-r', '-z', commit).split(b'\0'):
        if not entry:
            continue
        metadata, path = entry.split(b'\t', 1)
        mode, kind, sha = metadata.decode('ascii').split()
        actual[path.decode('utf-8')] = (mode, sha) if kind == 'blob' else None
    mismatches = [dict(path=path, expected=expected, actual=actual.get(path))
                  for path, expected in sorted(pins.items()) if actual.get(path) != expected]
    # Explicitly scoped: imported paths only; not an exhaustive tree or execution gate.
    return dict(commit=commit, imported_paths=len(pins), mismatches=mismatches,
                scope='ledger-imported Git blobs and modes only')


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
