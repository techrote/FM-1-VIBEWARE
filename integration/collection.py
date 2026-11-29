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

QA_REF = 'eca399a720633c1ffd3674e07c80c52f9ff0cf57'
QA_FILES = {
    'selector.py': '11a8841289b54601bf8ab0316e93fe3040b0bc06',
    'native-packages.json': '16849363323da154730be25e7e7391f96f2c77b0',
    'SELECTOR.md': '240f0c783c08b8e0ed4e7dd4cc0226ff96582f2c',
}
# source, author run, artifact, original archive SHA256, entrypoint, DLL
PINS = {
    'chronomorph': ('ec099e9a282caf8a8ec8e806c45376ec26e93fdc', 46206330820, 15288085620, '0ce2e1e95d41b522b169c256490e877f1f15b60dacb4a5040d757978876f2c30', 'live.py', 'chronomorph-live.dll'),
    'ecophon': ('2a15c3f3fe024367804a220674980e16b9698c23', 46200588424, 15285850045, 'efc5c5f41e726e6da3b1c9b8f6d5c7bc0db1105b0ce308b74771749aa44e1be8', 'live.py', 'ecof.dll'),
    'xenoresonator': ('6f6cbee016631eb06557addd232b728079a67388', 46196360862, 15284191639, 'dcf386fc3eb981f03be9afbcff7789c49465801e64dd887cf2a8e3ec3e676bc9', 'live.py', 'live.dll'),
    'grimoire': ('a08c66afd7471f0c320d415cde730a0abf422c36', 46191928057, 15282500863, 'b5f0b77882f544a5a4794fa34d34a6c1dea2136704d48ed4307e663882318ce3', 'host.py', 'orbit.dll'),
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
        (stage / 'collection.json').write_text(json.dumps(receipt, indent=2) + '\n', encoding='utf-8')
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
