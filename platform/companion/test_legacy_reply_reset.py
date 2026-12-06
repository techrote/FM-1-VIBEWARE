#!/usr/bin/env python3
"""Run the actual legacy reply functions with a pinned Dinghy reset I/O model."""
import argparse
from pathlib import Path
import subprocess
import tempfile


def main():
    here = Path(__file__).resolve().parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source-dir', type=Path, default=here)
    parser.add_argument('--expect-original', action='store_true')
    args = parser.parse_args()
    shared = args.source_dir / 'legacy_usb_service.h'
    epoch_service = shared.exists()
    if epoch_service:
        source = shared.read_text()
        start = source.index('static uint32_t legacy_reset_epoch')
        end = source.index('/* Caller holds IRQ exclusion', start)
        prefix = source[start:end]
        start = source.index('static int try_reply(')
        end = source.index('static void companion_service(', start)
        bodies = [prefix + source[start:end]]
    else:
        bodies = []
        for name in ('xeno_app.c', 'grimoire_app.c'):
            source = (args.source_dir / name).read_text()
            start = source.index('static int try_reply(')
            end = source.index('static void companion_service(', start)
            bodies.append(source[start:end])
        if bodies[0] != bodies[1]:
            raise RuntimeError('legacy reply implementations differ')
    with tempfile.TemporaryDirectory(prefix='legacy reply reset ') as tmp:
        tmp = Path(tmp)
        (tmp / 'reply.inc').write_text(bodies[0])
        for cc in ('gcc', 'clang'):
            exe = tmp / cc
            subprocess.run([cc, '-std=c11', '-Wall', '-Wextra', '-Werror', '-O2',
                            '-fsanitize=undefined', '-fno-sanitize-recover=all',
                            f'-DFIXED={int(not args.expect_original)}', f'-DEPOCH_SERVICE={int(epoch_service)}', '-I', str(tmp),
                            str(here / 'test_legacy_reply_reset.c'), '-o', str(exe)], check=True)
            result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
            print(cc, result.stdout, end='')
            if result.returncode != int(args.expect_original) or result.stderr:
                raise RuntimeError(f'{cc} unexpected regression outcome: {result.returncode}: {result.stderr}')


if __name__ == '__main__':
    main()
