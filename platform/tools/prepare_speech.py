"""Exact #115/#112 owner setup. Python 3.9+, no dependencies/network/physical I/O.
Prepare only by default; --run executes the Windows host, never a device.
"""
import argparse
import hashlib
import json
from pathlib import Path
import os
import struct
import subprocess
import sys
import wave
import zipfile

HOST = 'd879fc5a92445c931951ebf250c9fd723c0d9d19bf798b77e673736f624732d6'
TARGET = '4951f63c824dac1be2cc0619cc53fbed4f13fa516edc0ed2bbd8dcd154f028d2'
IMAGES = {
    'chimeravox': '61c7b69a4cb4385e72947466b6711fca7db12c50aebe7aa1a5307464ba82e6af',
    'semantic_herald': '101b0e8cf93a584bfc7db0ba2ba63c2c588212250b11ec9670aba01af6dab41d',
}
EXE = 'cydaux-population-usb.exe'
COMMANDS = 'LCD SNAP\nLCD SNAP\nKEY PLAY\nADVANCE 100\nLCD SNAP\nKEY HOME\nADVANCE 150\nLCD SNAP\nQUIT\n'


def require(ok, message):
    if not ok:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def verified_archives(host_path, target_path):
    # Authenticate the complete archive bytes before processing any member.
    import io
    archives = []
    for path, digest in ((host_path, HOST), (target_path, TARGET)):
        data = path.read_bytes()
        require(sha(data) == digest, 'Archive SHA256 mismatch: ' + str(path))
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            names = z.namelist()
            require(len(names) == len(set(names)) and z.testzip() is None, 'Invalid ZIP')
            if digest == HOST:
                manifest = dict(line.split('  ', 1)[::-1] for line in z.read('SHA256SUMS').decode('ascii').splitlines())
                require(len(manifest) == 12 and set(names) == set(manifest) | {'SHA256SUMS'}, 'Host inventory mismatch')
                require(all(Path(n).name == n and '/' not in n and '\\' not in n for n in names), 'Unsafe host path')
                require(all(sha(z.read(n)) == h for n, h in manifest.items()), 'Host member hash mismatch')
                require(EXE in manifest, 'Missing Windows host')
                archives.append({n: z.read(n) for n in names})
            else:
                images = {}
                for name, pin in IMAGES.items():
                    member = name + '-companion-emulator.xip.bin'
                    raw = z.read(member)
                    require(sha(raw) == pin, 'Target image hash mismatch: ' + name)
                    images[member] = raw
                archives.append(images)
    return archives


def prepare(host_path, target_path, output):
    host, images = verified_archives(host_path, target_path)
    output.mkdir()  # Refuse existing directories, even empty ones.
    for name, data in {**host, **images}.items():
        (output / name).write_bytes(data)
    (output / 'prepared.json').write_text(json.dumps({'host_archive': HOST, 'target_archive': TARGET, 'images': IMAGES, 'execution': 'NOT RUN'}, indent=2), encoding='utf-8')


def verify_capture(out, stdout):
    lines = stdout.splitlines()
    require(len(lines) == 9 and lines[0].startswith('CYDAUX_USB READY '), 'Unexpected command response')
    a, b = [line.split() for line in lines[1:3]]
    require(a[:2] == b[:2] == ['CYDAUX_USB', 'LCD'] and a[2] == b[2] and a[4:] == b[4:] and a[3] == '1' and b[3] == '2', 'LCD advance or response mismatch')
    frames = [(out / f'lcd-{i:02}.bmp').read_bytes() for i in range(1, 5)]
    require(all(x[:2] == b'BM' and struct.unpack_from('<ii', x, 18) == (240, 240) for x in frames), 'Invalid LCD image')
    require(frames[0] == frames[1] and frames[2] != frames[3], 'LCD repeat or panic mismatch')
    require(lines[3].split()[-1] == 'PLAY' and lines[6].split()[-1] == 'HOME', 'Panel response mismatch')
    counts = []
    for i, line in enumerate((lines[4], lines[7]), 1):
        fields = line.split()
        require(fields[:2] == ['CYDAUX_USB', 'PCM'], 'Unexpected PCM response')
        with wave.open(str(out / f'advance-{i:02}.wav'), 'rb') as w:
            require((w.getnchannels(), w.getsampwidth(), w.getframerate()) == (2, 2, 44100), 'Unexpected WAV format')
            raw = w.readframes(w.getnframes())
        pcm = struct.unpack('<' + 'h' * (len(raw) // 2), raw)
        measured = (len(pcm), sum(v != 0 for v in pcm), sum(v != 0 for v in pcm[-4410:]))
        require(measured == tuple(map(int, fields[3:])) and len(pcm) >= 4410, 'PCM receipt mismatch')
        require(any(pcm) if i == 1 else not any(pcm[-4410:]), 'PLAY audio or panic silence failed')
        counts.append(measured)
    return counts


def run_demo(exe, image, out):
    out.mkdir()
    p = subprocess.run([str(exe), str(image), str(out)], input=COMMANDS, text=True, capture_output=True, timeout=150, cwd=out)
    (out / 'command-receipt.txt').write_text(p.stdout + '\nSTDERR:\n' + p.stderr, encoding='utf-8')
    p.check_returncode()
    return verify_capture(out, p.stdout)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('host_zip', type=Path)
    p.add_argument('target_zip', type=Path)
    p.add_argument('fresh_output', type=Path)
    p.add_argument('--run', action='store_true', help='Execute Windows emulator host locally after verification')
    a = p.parse_args()
    if a.run and os.name != 'nt':
        p.error('--run requires native Windows; preparation alone is portable')
    out = a.fresh_output.resolve()
    prepare(a.host_zip, a.target_zip, out)
    print('Verified and prepared:', out)
    if a.run:
        results = {}
        for name in IMAGES:
            results[name] = run_demo(out / EXE, out / (name + '-companion-emulator.xip.bin'), out / (name + ' captures'))
        (out / 'local-execution.json').write_text(json.dumps({'scope': 'owner local emulator; not physical or independent QA', 'pcm_counts': results}, indent=2), encoding='utf-8')
        print('Local emulator PLAY/LCD/HOME assertions passed for both instruments.')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError, zipfile.BadZipFile) as e:
        print('FAILED:', e, file=sys.stderr)
        sys.exit(1)
