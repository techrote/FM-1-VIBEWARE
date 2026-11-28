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

QA_REF = '53eedad2fac561e0ce17d3dec1aee0a5780d4e76'
QA_FILES = {
    'selector.py': '11a8841289b54601bf8ab0316e93fe3040b0bc06',
    'native-packages.json': 'e6c5b58c69daa897ba42786e9ca7628198f4b17a',
    'SELECTOR.md': '240f0c783c08b8e0ed4e7dd4cc0226ff96582f2c',
}
# source, author run, artifact, original archive SHA256, entrypoint, DLL
PINS = {
    'chronomorph': ('f195c8716c51fc347649b918ff24d28ed46cc34b', 46186260720, 15279473591, '7eab24bb1560520cbdf3ab2096d049e13ad905d4f8d4a9a3846fdd4bf6746df3', 'live.py', 'chronomorph-live.dll'),
    'ecophon': ('2cc975334d30a6517b43efa26b9ca86e52b46fb8', 46180301532, 15277437134, 'fef2f28283b53dc4903bc7110eb41893b4c3824ab9d19af9d46e9c3964d1b81f', 'live.py', 'ecof.dll'),
    'xenoresonator': ('487c38cb5f08b0dee8af762dfd0d2deb1089e95b', 46185552898, 15279029719, 'fb688633164e6d497ce511633fc473ef824d972ef5b65431c2dd93f1b607dacf', 'live.py', 'live.dll'),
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
