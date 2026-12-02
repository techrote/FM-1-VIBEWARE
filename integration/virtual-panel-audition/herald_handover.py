"""Private paired Herald handover audition. Linux x86-64, no physical I/O."""
import argparse
import hashlib
import html
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile

PINS = (
    ('supervisor', '0dc2851238b4c1b1b703cf3cae59682ebc00ba30', 'c206d154d4bb83c4e4a4a33406e2052f1428a52dfdee878968a4e1a0f18950cf'),
    ('host', 'beaf79740e2f3aafb43e9ffbfc826385e5ff4f39', '4e31f1d1563a5128a8913d3fa774d2ab4032376518e57cd64f3eca7fe4f7fbc4'),
    ('target', 'c985de9624f16bb67b1912f25f2805ab6bf21576', '4951f63c824dac1be2cc0619cc53fbed4f13fa516edc0ed2bbd8dcd154f028d2'),
)
IMAGE = 'semantic_herald-companion-emulator.xip.bin'
XIP = '101b0e8cf93a584bfc7db0ba2ba63c2c588212250b11ec9670aba01af6dab41d'
if not __debug__:
    raise RuntimeError('Validation requires assertions; do not use Python -O')


def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def extract(archives, root):
    for archive, (name, _, digest) in zip(archives, PINS):
        assert sha(archive) == digest, 'Wrong pinned archive: ' + name
        dest = root/name
        with zipfile.ZipFile(archive) as z:
            assert z.testzip() is None
            z.extractall(dest)  # authenticated immutable inputs
        if name != 'target':
            for line in (dest/'SHA256SUMS').read_text().splitlines():
                h, path = line.split(None, 1)
                assert sha(dest/path.strip()) == h
    source = root/'supervisor/source'
    manifest = json.loads((root/'supervisor/source-manifest.json').read_text())
    assert manifest['source_commit'] == PINS[0][1]
    for item in manifest['files']:
        data = (source/item['path']).read_bytes()
        assert len(data) == item['bytes']
        assert hashlib.sha1(f'blob {len(data)}\0'.encode()+data).hexdigest() == item['git_blob']
    exe = root/'host/cydaux-population-usb'; exe.chmod(0o700)
    image = root/'target'/IMAGE
    assert sha(image) == XIP
    assert json.loads((root/'target/semantic_herald-companion-xip.json').read_text())['purpose'] == 'emulator-only'
    return source, exe, image


def pixels(path):
    b = path.read_bytes(); offset = struct.unpack_from('<I', b, 10)[0]
    w, h = struct.unpack_from('<ii', b, 18)
    assert (w, abs(h), struct.unpack_from('<H', b, 28)[0]) == (240, 240, 24)
    rows = [b[offset+y*720:offset+(y+1)*720] for y in range(240)]
    return rows[::-1] if h > 0 else rows


def exercise(route):
    rows = []
    def tap(x,y): return route.command(f'tap {x} {y}')
    def key(k):
        route.target.send('KEY '+k)
        t, actual = route.target.read('CYDAUX_USB KEY ').split()
        assert actual == k
        route.endpoint.now = int(t); route.sync()
    def capture(label, ms, sounding, snap=True, tail=False):
        a = route.advance(ms)
        assert (a['nonzero_samples'] > 0) if sounding else (a['tail_nonzero_samples'] == 0 if tail else a['nonzero_samples'] == 0)
        row = {'label': label, 'audio': a}
        if snap:
            route.target.send('LCD SNAP')
            t, index, rev, frames = map(int, route.target.read('CYDAUX_USB LCD ').split())
            assert t == route.endpoint.now
            p = route.out/f'lcd-{index:02}.bmp'; pixels(p)
            row['lcd'] = {'file':p.name,'sha256':sha(p),'revision':rev,'frames':frames}
            route.command('frame '+str(route.out/f'cyd-{index:02}.ppm'))
        rows.append(row)
    route.connect(701)
    for _ in range(3): tap(280,48)
    tap(80,180); assert 'QUEUED' in route.flush(2)['notice']
    capture('Companion speech',160,True)
    key('PLAY'); capture('Local PLAY takes control',100,True)
    key('HOME'); capture('Local HOME mutes',100,False)
    key('PLAY'); capture('Unchanged PLAY suppressed',100,False)
    a,b = [pixels(route.out/r['lcd']['file']) for r in rows[2:4]]
    changed = [(x,y) for y in range(240) for x in range(240) if a[y][x*3:x*3+3] != b[y][x*3:x*3+3]]
    assert changed and all(y in range(224,234) for x,y in changed)
    route.retire(); assert not route.command('take')['tx']
    retired = route.endpoint.now
    capture('Retired session: partial lease',487,False,False)
    elapsed = route.endpoint.now-retired
    assert route.connect(702)['ready']
    assert route.lease_wait['nonzero_samples'] == 0
    rows.append({'label':'Remaining lease guard','audio':route.lease_wait})
    capture('Fresh session: no replay',100,False)
    tap(200,110); tap(120,220); tap(280,65); tap(40,220)
    tap(80,180); assert 'QUEUED' in route.flush(2)['notice']
    capture('Explicit new revision: companion retakes',160,True)
    tap(240,180); route.flush(2); capture('Remote panic',150,False,tail=True)
    route.retire(); route.command('quit'); assert route.client.p.wait(timeout=10)==0
    route.target.send('QUIT'); assert route.target.p.wait(timeout=10)==0
    return {'captures':rows,'suppression_changed_pixels':len(changed),'partial_elapsed_ms':elapsed,'guard_ms':1510}


def build(archives,out):
    archives = [p.resolve() for p in archives]; out=out.resolve()
    out.mkdir(exist_ok=False)
    try:
        with tempfile.TemporaryDirectory(prefix='Herald handover ') as tmp:
            root=Path(tmp); source,exe,image=extract(archives,root)
            log=out/'build.log'
            with log.open('w') as f:
                for cmd in (['cmake','-S',str(source),'-B',str(root/'build'),'-DCMAKE_BUILD_TYPE=Release'], ['cmake','--build',str(root/'build'),'--target','fm1-simulator','-j','4']):
                    subprocess.run(cmd,stdout=f,stderr=subprocess.STDOUT,check=True,timeout=180)
            sys.path.insert(0,str(source/'tools'))
            from population_simulator_route import SimulatorRoute
            with SimulatorRoute(root/'build/fm1-simulator',exe,image,'semantic_herald',out/'captures') as route:
                receipt=exercise(route)
        receipt['pins']=PINS; receipt['xip_sha256']=XIP
        (out/'receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
        page=['<!doctype html><meta charset="utf-8"><title>Herald handover</title><style>body{font:16px system-ui;max-width:1100px;margin:24px auto;background:#151a22;color:#eee}main{display:grid;grid-template-columns:repeat(auto-fit,minmax(260px,1fr));gap:16px}article{padding:16px;background:#242b35}img{width:240px;image-rendering:pixelated}audio{width:100%}a{color:#aaddff}</style><h1>Semantic Herald — paired handover</h1><p>Actual virtual FM-1 target PCM and LCD. No physical or listening claim. Local keys and CYD touches share one emulated target; reconnect waits for the old lease to expire.</p><main>']
        for row in receipt['captures']:
            a=row['audio']; page.append('<article><h3>'+html.escape(row['label'])+'</h3>')
            if 'lcd' in row: page.append(f'<img src="captures/{row["lcd"]["file"]}" alt="Actual FM-1 LCD">')
            page.append(f'<audio controls preload="none" src="captures/{a["file"]}"></audio><p>{a["stereo_frames"]} stereo frames; {a["nonzero_samples"]} nonzero values</p></article>')
        page.append('</main><p><a href="receipt.json">Execution receipt</a></p>')
        (out/'listen.html').write_text('\n'.join(page))
        return receipt
    except BaseException:
        shutil.rmtree(out); raise


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('supervisor','host','target','output'): p.add_argument(name,type=Path)
    a=p.parse_args(); build([a.supervisor,a.host,a.target],a.output)
