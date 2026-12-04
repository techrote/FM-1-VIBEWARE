"""Render a saved Body Lab preparation through the existing native fixture engine.
No browser, target, network or new DSP. Requires Python 3 and a native GCC-compatible compiler.
"""
import argparse
import itertools
import json
import pathlib
import struct
import subprocess
import tempfile
import wave

ROOT = pathlib.Path(__file__).resolve().parent
LIVE = ROOT.parent
CORE = LIVE.parent / 'core' if (LIVE.parent / 'core').is_dir() else LIVE.parent.parent / 'xenoresonator-performance'
GRAPH = LIVE if (LIVE / 'graph.h').is_file() else LIVE.parent / 'host_resonance_graph'
RANGES = ((0,3),(-12,12),(0,127),(0,127),(0,127),(0,127),(0,127),(0,256))


def bounded(v, low, high):
    return type(v) is int and low <= v <= high


def json_integral(v, low, high):
    # JSON numbers use JS-compatible bounded integral semantics, not token spelling.
    return type(v) in (int, float) and low <= v <= high and v == int(v)


def reject_constant(token):
    raise ValueError('invalid JSON constant: ' + token)


def read_preparation(path):
    with path.open('rb') as f:
        raw = f.read(4097)
    if len(raw) > 4096:
        raise ValueError('preparation exceeds 4096 bytes')
    doc = json.loads(raw.decode('utf-8'), parse_constant=reject_constant)
    if not isinstance(doc, dict) or doc.get('format') != 'vibeware.xeno.preparation' or not json_integral(doc.get('version'),1,1):
        raise ValueError('unsupported preparation format/version')
    p = doc.get('preparation')
    if not isinstance(p, dict) or not isinstance(p.get('name'), str):
        raise ValueError('missing preparation/name')
    bodies, links = p.get('bodies'), p.get('links')
    if not isinstance(bodies,list) or len(bodies)!=4 or not all(isinstance(b,list) and len(b)==8 and all(json_integral(v,*r) for v,r in zip(b,RANGES)) for b in bodies):
        raise ValueError('invalid body settings')
    if not isinstance(links,list) or len(links)!=6 or not all(json_integral(v,0,127) for v in links):
        raise ValueError('invalid resonance links')
    if not json_integral(p.get('gain'),0,2048) or not json_integral(p.get('velocity'),1,127):
        raise ValueError('invalid gain or velocity')
    # Normalize only after every setting passes; native score grammar is integer-only.
    return {**p, 'bodies': [[int(v) for v in b] for b in bodies],
            'links': [int(v) for v in links], 'gain': int(p['gain']),
            'velocity': int(p['velocity'])}


def score(p, notes, hold, tail):
    rows = []
    def e(t,op,s,a=0,b=0,c=0): rows.append((t,op,s,a,b,c))
    for i,(m,iv,ex,d,co,ca,cb,pan) in enumerate(p['bodies']):
        e(0,4,i,m); e(0,5,i,iv); e(0,7,i,ex,d,co)
        e(0,6,i,0,ca); e(0,6,i,1,cb); e(0,10,i,pan)
    for (i,j),v in zip(itertools.combinations(range(4),2),p['links']):
        e(0,12,i,j,v)
    e(0,11,-1,p['gain'])
    for n in notes: e(0,0,-1,n,p['velocity'])
    for n in notes: e(hold,1,-1,n)
    return f'12345 0 {hold+tail} 4\n'+''.join(' '.join(map(str,r))+'\n' for r in rows)


def build_native(cc, temp):
    flags = ['-std=c11','-O2','-Wall','-Wextra','-Werror','-I'+str(CORE),'-I'+str(GRAPH)]
    obj, exe = temp/'verify.o', temp/'audition.exe'
    subprocess.run([cc,*flags,'-Dmain=xeno_fixture_main','-c',str(LIVE/'verify.c'),'-o',str(obj)],check=True,timeout=60)
    subprocess.run([cc,*flags,str(CORE/'xeno.c'),str(LIVE/'live.c'),str(ROOT/'native_stdout.c'),str(obj),'-o',str(exe)],check=True,timeout=60)
    return exe


def render(p, notes, hold, tail, cc):
    with tempfile.TemporaryDirectory(prefix='xeno-audition-') as d:
        temp = pathlib.Path(d)
        fixture = temp/'score.txt'
        fixture.write_text(score(p,notes,hold,tail),encoding='ascii')
        exe = build_native(cc,temp)
        pcm = subprocess.check_output([str(exe),str(fixture),str(p['gain']),'113'],timeout=60)
    expected = (hold+tail+300)*24*4
    if len(pcm)!=expected or any(pcm[-300*24*4:]):
        raise RuntimeError('native PCM length or terminal silence mismatch')
    return pcm


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('preparation',type=pathlib.Path)
    parser.add_argument('output',type=pathlib.Path)
    parser.add_argument('--notes',nargs='+',type=int,default=[60,64,67,72])
    parser.add_argument('--hold-ms',type=int,default=500)
    parser.add_argument('--tail-ms',type=int,default=400)
    parser.add_argument('--cc',default='gcc')
    a=parser.parse_args()
    try:
        if not 1<=len(a.notes)<=4 or len(set(a.notes))!=len(a.notes) or not all(bounded(n,36,84) for n in a.notes):
            raise ValueError('provide 1–4 distinct MIDI notes in 36..84')
        if not bounded(a.hold_ms,1,10000) or not bounded(a.tail_ms,1,10000):
            raise ValueError('hold and tail must each be 1..10000 ms')
        if a.output.exists(): raise FileExistsError('output already exists')
        p=read_preparation(a.preparation)
        pcm=render(p,a.notes,a.hold_ms,a.tail_ms,a.cc)
        with a.output.open('xb') as f, wave.open(f,'wb') as w:
            w.setparams((2,2,24000,0,'NONE','not compressed'))
            w.writeframes(pcm)
        peak=max(abs(s[0]) for s in struct.iter_unpack('<h',pcm))
        print(f'{len(pcm)//4} stereo frames, peak {peak}/32768, terminal 300 ms silence')
    except (ValueError,OSError,RuntimeError,RecursionError,subprocess.SubprocessError) as e:
        parser.exit(1,f'Audition failed: {e}\n')


if __name__=='__main__': main()
