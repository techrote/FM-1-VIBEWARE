"""Prepare a private local audition collection; never redistribute firmware or binaries."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

QA_REF = '3f04306e7553e8b1e549e0dd840c4eaeca4eabf0'
QA_FILES = {
    'selector.py': '11a8841289b54601bf8ab0316e93fe3040b0bc06',
    'native-packages.json': '3d21c7f7c1a8a40aadeb0042289f3a73cc062053',
    'SELECTOR.md': '240f0c783c08b8e0ed4e7dd4cc0226ff96582f2c',
}
# source, author run, artifact, original archive SHA256, entrypoint, DLL
PINS = {
    'chronomorph': ('fc82c04090d0d54fe33e7fe147af02002cf5f80d', 46220606851, 15292924985, '6755d71a99dc855cb33316b2103c9b4853c0665ce987ed3a48225feadddd523c', 'live.py', 'chronomorph-live.dll'),
    'ecophon': ('24c0dd4df8df30506ba04ec0c43cf77356df8098', 46223955634, 15294863658, 'a19a43cf9daadbe1dc6b7b678717597cee77ea1b48d6f86a0f66431d8efd0ddb', 'live.py', 'ecof.dll'),
    'xenoresonator': ('6f6cbee016631eb06557addd232b728079a67388', 46196360862, 15284191639, 'dcf386fc3eb981f03be9afbcff7789c49465801e64dd887cf2a8e3ec3e676bc9', 'live.py', 'live.dll'),
    'grimoire': ('8d4ae4cc54c1775b81d9523057db2dcc75996cad', 46224953508, 15295168809, 'd937d8baa54c700f2cacb0358a14f45792bd2168a387068f5d5dec7629b71a3a', 'host.py', 'orbit.dll'),
}
LIMIT = 50_000_000


def blob_sha(data):
    return hashlib.sha1(f'blob {len(data)}\0'.encode() + data).hexdigest()


def verify_selector(root):
    for name, expected in QA_FILES.items():
        if blob_sha((root / name).read_bytes()) != expected:
            raise ValueError(f'QA source identity mismatch: {name}')
    records = json.loads((root / 'native-packages.json').read_text(encoding='utf-8'))['packages']
    if len(records) != len(PINS) or {p['id'] for p in records} != set(PINS):
        raise ValueError('QA pin inventory mismatch')
    for p in records:
        if tuple(p[k] for k in ('source', 'run', 'artifact', 'sha256', 'entry', 'library')) != PINS[p['id']] or not p['qa_run']:
            raise ValueError('QA pin mismatch')


def verify_archives(root):
    records = []
    for name, (source, run, artifact, digest, entry, dll) in PINS.items():
        path = root / (name + '.zip')
        if not path.is_file() or path.stat().st_size > LIMIT:
            raise ValueError(f'Missing or oversized archive: {name}')
        raw = path.read_bytes()
        if hashlib.sha256(raw).hexdigest() != digest:
            raise ValueError(f'Original archive SHA-256 mismatch: {name}')
        with zipfile.ZipFile(path) as z:
            infos = z.infolist()
            if len(infos) > 200 or sum(i.file_size for i in infos) > LIMIT or z.testzip() is not None:
                raise ValueError(f'Invalid ZIP integrity/bounds: {name}')
            if not {entry, dll} <= set(z.namelist()):
                raise ValueError(f'Missing native payload: {name}')
            records.append(dict(id=name, source=source, run=run, artifact=artifact, sha256=digest, size=len(raw), entries=len(infos)))
    return dict(schema=1, kind='private-native-audition', qa_ref=QA_REF, archives=records)


def prepare(archives, out):
    if out.exists():
        raise FileExistsError(out)
    out.parent.mkdir(parents=True, exist_ok=True)
    # Stage then verify copied bytes, so input changes cannot silently enter the collection.
    with tempfile.TemporaryDirectory(prefix='.vibeware-', dir=out.parent) as tmp:
        stage = Path(tmp) / 'collection'
        stage.mkdir()
        for name in PINS:
            src = archives / (name + '.zip')
            if not src.is_file() or src.stat().st_size > LIMIT:
                raise ValueError(f'Missing or oversized archive: {name}')
            shutil.copyfile(src, stage / src.name)
        receipt = verify_archives(stage)
        (stage / 'collection.json').write_bytes((json.dumps(receipt, indent=2) + '\n').encode('utf-8'))
        os.rename(stage, out)
    return receipt


def fetch_collection(out, selector):
    """Explicit owner-requested retrieval of the four original, pinned ZIPs."""
    if out.exists():
        raise FileExistsError(out)
    verify_selector(selector)
    gh = shutil.which('gh')
    if gh is None:
        raise RuntimeError('GitHub CLI (gh) required; authenticate with gh auth login first')
    out.parent.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, GH_PROMPT_DISABLED='1', GH_NO_UPDATE_NOTIFIER='1', GH_DEBUG='')
    with tempfile.TemporaryDirectory(prefix='.vibeware-fetch-', dir=out.parent) as tmp:
        downloads = Path(tmp)
        for name, (_, _, artifact, digest, _, _) in PINS.items():
            path = downloads / (name + '.zip')
            endpoint = f'/repos/techrote/FM-1-VIBEWARE/actions/artifacts/{artifact}/zip'
            with path.open('wb') as stream:
                subprocess.run([gh, 'api', '--hostname', 'github.com', '--method', 'GET', endpoint],
                               stdout=stream, env=env, check=True, timeout=180)
            if path.stat().st_size > LIMIT or hashlib.sha256(path.read_bytes()).hexdigest() != digest:
                raise ValueError(f'Original archive SHA-256 or size mismatch: {name}')
        # Reuse the ordinary verified assembly path; never publish a partial collection.
        return prepare(downloads, out)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('command', choices=('check', 'prepare', 'probe', 'launch', 'fetch'))
    ap.add_argument('archives', type=Path)
    ap.add_argument('--out', type=Path)
    ap.add_argument('--selector', type=Path, default=Path(__file__).with_name('qa-selector'))
    ap.add_argument('--instrument', choices=PINS)
    a = ap.parse_args()
    if a.command == 'prepare':
        if a.out is None:
            ap.error('--out is required')
        result = prepare(a.archives, a.out)
    elif a.command == 'fetch':
        if a.out is not None or a.instrument is not None:
            ap.error('fetch takes the destination as its positional argument')
        result = fetch_collection(a.archives, a.selector)
    else:
        result = verify_archives(a.archives)
    print(json.dumps(result, indent=2), flush=True)
    if a.command in ('probe', 'launch'):
        verify_selector(a.selector)
        if a.command == 'launch' and a.instrument is None:
            ap.error('--instrument is required for launch')
        for name in [a.instrument] if a.instrument else PINS:
            cmd = [sys.executable, str((a.selector / 'selector.py').resolve()), name, str((a.archives / (name + '.zip')).resolve())]
            if a.command == 'probe':
                cmd.append('--probe')
            subprocess.run(cmd, check=True)


if __name__ == '__main__':
    main()
