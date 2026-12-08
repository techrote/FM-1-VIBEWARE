"""Copy and verify the finite CYBER204 audition assets without altering the engine."""
import argparse
import hashlib
from pathlib import Path
import shutil

ASSETS = {
    'preparations/estuary-canon.json': '464935bdd361aac949058becc060041ef2a31200',
    'scores/estuary-canon.txt': '0249ff869c50463d066eecfcf8b2776e231169c5',
    'scores/estuary-fixed-habitat.txt': '54fee74817be7ffede1c65837ccb0c6ce135b38d',
    'ESTUARY-CANON.txt': 'f3ceb8f9ffbcd153bae0f6b89193ef48ce0a936f',
}


def verify_assets(root):
    for name, expected in ASSETS.items():
        data = (root / name).read_bytes()
        actual = hashlib.sha1(b'blob ' + str(len(data)).encode('ascii') + b'\0' + data).hexdigest()
        if actual != expected:
            raise RuntimeError('Estuary asset identity mismatch: ' + name)


def copy_assets(source, destination):
    verify_assets(source)
    for name in ASSETS:
        if (destination / name).exists():
            raise FileExistsError(str(destination / name))
    for name in ASSETS:
        target = destination / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source / name, target)
    verify_assets(destination)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('destination', type=Path)
    p.add_argument('--verify', action='store_true')
    a = p.parse_args()
    if a.verify:
        verify_assets(a.destination)
    else:
        copy_assets(Path(__file__).resolve().parent, a.destination)
    print('PASS: exact Estuary asset and instruction identities')
