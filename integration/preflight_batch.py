"""Exercise a proposed package transition without altering the accepted launcher pins."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
import zipfile


SELECTOR_SHA = '11a8841289b54601bf8ab0316e93fe3040b0bc06'
IDS = {'chronomorph', 'ecophon', 'xenoresonator', 'grimoire'}


def blob_sha(raw):
    return hashlib.sha1(f'blob {len(raw)}\0'.encode() + raw).hexdigest()


def preflight(batch, archives, selector_path):
    if batch['schema'] != 1 or batch['disposition'] != 'Draft/HOLD':
        raise ValueError('Unexpected batch schema or disposition')
    records = batch['packages']
    if len(records) != len(IDS) or {p['id'] for p in records} != IDS:
        raise ValueError('Invalid package inventory')
    if blob_sha(selector_path.read_bytes()) != SELECTOR_SHA:
        raise ValueError('Unexpected QA selector source identity')
    spec = importlib.util.spec_from_file_location('qa_selector', selector_path)
    selector = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(selector)
    receipt = []
    for p in records:
        archive = archives / (p['id'] + '.zip')
        with tempfile.TemporaryDirectory(prefix='VIBEWARE successor preflight ') as tmp:
            root = Path(tmp)
            wavs = selector.verified_extract(archive, root, p)
            with zipfile.ZipFile(archive) as z:
                if z.testzip() is not None:
                    raise ValueError('Archive CRC failure')
                revisions = [i for i in z.namelist() if i.casefold() == 'source-revision.txt']
                if revisions and (len(revisions) != 1 or z.read(revisions[0]).decode().strip() != p['source']):
                    raise ValueError('Embedded source revision mismatch')
                receipt.append(dict(id=p['id'], source=p['source'], artifact=p['artifact'],
                                    sha256=p['sha256'], entries=len(z.infolist()),
                                    wavs=len(wavs), embedded_revision=bool(revisions),
                                    entry_sha256=hashlib.sha256((root / p['entry']).read_bytes()).hexdigest(),
                                    library_sha256=hashlib.sha256((root / p['library']).read_bytes()).hexdigest()))
    return dict(schema=1, disposition='Draft/HOLD', selector_blob=SELECTOR_SHA,
                scope='prospective extraction only; no native execution or catalogue promotion', packages=receipt)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('archives', type=Path)
    ap.add_argument('--selector', type=Path, required=True)
    ap.add_argument('--batch', type=Path, default=Path(__file__).with_name('package-batch-007.json'))
    args = ap.parse_args()
    print(json.dumps(preflight(json.loads(args.batch.read_text(encoding='utf-8')),
                               args.archives, args.selector), indent=2))


if __name__ == '__main__':
    main()
