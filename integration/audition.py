"""Interactive private audition launcher using the pinned collection tool."""
import argparse
from pathlib import Path
import subprocess
import sys

import collection

HERE = Path(__file__).resolve().parent


def choose(read=input, write=print):
    names = tuple(collection.PINS)
    for i, name in enumerate(names, 1):
        write(f'{i}. {name.capitalize()}')
    write('Q. Quit')
    while True:
        try:
            answer = read('Instrument: ').strip().lower()
        except (EOFError, KeyboardInterrupt):
            return None
        if answer == 'q':
            return None
        for i, name in enumerate(names, 1):
            if answer in (str(i), name):
                return name
        write('Choose a listed number or instrument name, or Q.')


def main(argv=None, read=input, write=print, run=subprocess.run):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=HERE / 'Owner audition')
    parser.add_argument('--probe', action='store_true', help='Native readiness only; no browser')
    args = parser.parse_args(argv)
    directory = args.directory.resolve()
    if not directory.is_dir():
        write(f'Collection not found: {directory}')
        write('Use collection.py fetch or prepare first. No implicit downloads.')
        return 2
    name = choose(read, write)
    if name is None:
        return 0
    # Do not bypass any collection or QA-selector verification, or start another
    # process before the selected instrument's existing selector exits.
    command = [sys.executable, str(HERE / 'collection.py'),
               'probe' if args.probe else 'launch', str(directory),
               '--instrument', name]
    return run(command, check=False).returncode


if __name__ == '__main__':
    raise SystemExit(main())
