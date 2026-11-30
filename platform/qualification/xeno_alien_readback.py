"""Separate numeric-state witness for frozen #50. Never substitutes for PCM QA."""
import hashlib
import io
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest
import wave
import zipfile

BASE = '84a8dca9b910499b57a041ed9be7ec6ee0ffb845'
ARCHIVE = '1578f624d9f4ec8a60778ea2985db46998ab79f5158eca0b3db86dfb2ece8eef'
FIELDS = ('material','excitation','damping','coupling','note','playing','morph','initialized')
CASES = {'matched': (3,0,100), 'low': (0,0,127), 'moderate': (16,6,100), 'moderate-high': (20,6,127)}
FRAMES = 179456
PERIPH = 'crates/fm1-soc/src/periph.rs'
SOC = 'crates/fm1-soc/src/lib.rs'
BLOBS = {PERIPH: '9e03b6e6ecbfba1570667759ef026bf41e9e9d4f', SOC: '2ab57f5d9832bed20441b5163acbe09d3a55fdb0', 'crates/fm1-live/src/main.rs': '24f17e8085d178eb1ea57791146f0d60b08ba9a1'}


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def check_identity(identity, reference):
    # flatten() returns segment tuples; JSON receipts contain arrays.
    # Compare the complete canonical receipt, including both digests and every segment.
    require(json.loads(json.dumps(identity)) == reference,
            'ELF/XIP identity differs from author')


def expected_dispatch(args):
    note, damping, coupling = args
    out = []
    def key(t, k):
        out.extend([(t, f'Key {{ id: {k}, down: true }}'), (t+100, f'Key {{ id: {k}, down: false }}')])
    key(600, 14+note)
    for t in range(800,1401,200):
        key(t,11)
    if damping:
        out.append((2450, f'Enc {{ enc: 2, clicks: {damping} }}'))
    if coupling != 100:
        out.append((2450, f'Enc {{ enc: 4, clicks: {coupling-100} }}'))
    key(2800,12)
    key(3700,8)
    return out


def readback(log, args, frames):
    dispatch = [(int(a),int(b),c) for a,b,c in re.findall(r'^vw dispatch (\d+) (\d+) (.+)$',log,re.M)]
    states = [(int(c),int(a),int(n),json.loads(v)) for c,a,n,v in re.findall(r'^vw state (\d+) (\d+) (\d+) (\[[^\n]+\])$',log,re.M)]
    drains = [int(c) for c in re.findall(r'^half \d+ ms (\d+)\s*$',log,re.M)]
    expected = expected_dispatch(args)
    require(len(dispatch)==len(expected) and [x[2] for x in dispatch]==[x[1] for x in expected], 'wrong dispatched actions')
    require(dispatch[0][0]>0 and all(a*600==dispatch[0][0]*t for (a,_,_),(t,_) in zip(dispatch,expected)), 'wrong scheduled event cycles')
    require(all(b>=a for a,b,_ in dispatch) and all(a[1]<=b[1] for a,b in zip(dispatch,dispatch[1:])), 'early/nonmonotonic dispatch')
    require(len(drains)*256==frames and frames>0 and [x[0] for x in states]==drains and all(a<b for a,b in zip(drains,drains[1:])), 'incomplete/nonmonotonic DMA state trace')
    require(all(len(v)==len(FIELDS) and all(type(x) is int and 0<=x<=255 for x in v) for _,_,_,v in states), 'invalid RAM values')
    play = next(b for _,b,c in dispatch if c=='Key { id: 12, down: true }')
    home = next(b for _,b,c in dispatch if c=='Key { id: 8, down: true }')
    before = [x for x in states if x[0]<play]
    active = [x for x in states if play<=x[0]<home and x[3][5]==1]
    after = [x for x in states if x[0]>=home]
    require(before and active and after, 'missing lifecycle observations')
    note,damping,coupling = args
    values = [2,105,damping,coupling,48+note]
    require(before[-1][3]==values+[0,0,1] and all(x[3][5]==0 for x in before), 'pre-PLAY numeric mismatch')
    require(all(x[3]==values+[1,0,1] for x in active), 'playing numeric mismatch')
    require(after[-1][3][5:]==[0,0,1], 'HOME failed to reach initialized inactive state')
    def row(x):
        return dict(cycle=x[0],dma_address=x[1],words=x[2],state=dict(zip(FIELDS,x[3])))
    return dict(dispatch=dispatch,pre_play=row(before[-1]),first_playing=row(active[0]),last_playing=row(active[-1]),final=row(after[-1]),drains=len(drains))


def patch_bytes(original, before, after):
    source=original.decode('utf-8')
    newline='\r\n' if '\r\n' in source else '\n'
    normalized=source.replace('\r\n','\n')
    require('\r' not in normalized and normalized.replace('\n',newline)==source and normalized.count(before)==1,'source anchor or newline drift')
    return normalized.replace(before,after,1).replace('\n',newline).encode('utf-8')


def pcm(data):
    with wave.open(io.BytesIO(data),'rb') as w:
        require((w.getnchannels(),w.getsampwidth(),w.getframerate(),w.getnframes())==(2,2,44100,FRAMES),'wrong WAV shape')
        raw=w.readframes(FRAMES)
    require(len(raw)==FRAMES*4 and any(raw) and not any(raw[-22050*4:]),'invalid PCM lifecycle')
    return raw


def main(archive, results):
    import xeno_alien_target as a
    r=a.runner
    require(os.name=='nt','native Windows target required')
    require(r.run(['git','rev-parse','HEAD'],r.ROOT)==BASE,'wrong frozen checkout')
    require(a.CASES==CASES and a.STATE_FIELDS==FIELDS,'frozen contract drift')
    require(r.sha(archive)==ARCHIVE,'author archive digest mismatch')
    results=results.resolve();results.mkdir()
    with zipfile.ZipFile(archive) as z, tempfile.TemporaryDirectory(prefix='VIBEWARE numeric target ') as d:
        require(z.testzip() is None and len(z.namelist())==len(set(z.namelist()))==234,'author archive integrity')
        pins=json.loads(z.read('pins.json'))
        require(pins['platform']==BASE and pins['cores']==a.PINS and pins['emulator']==r.EMU and pins['dinghy']==r.DINGHY and pins['compiler_archive_sha256']==r.TC,'author source identity mismatch')
        work=Path(d).resolve();dinghy,tc,emu,live=r.prepare(work,results)
        src=work/'emulator source'
        require(r.run(['git','rev-parse','HEAD'],src)==r.EMU and not r.run(['git','status','--porcelain','--untracked-files=no'],src),'dirty/wrong emulator source')
        for path,blob in BLOBS.items():
            require(r.run(['git','rev-parse','HEAD:'+path],src)==blob,'source blob mismatch: '+path)
        p=src/PERIPH
        p.write_bytes(patch_bytes(p.read_bytes(), 'let (_, a) = self.script.pop_front().unwrap();\n            self.apply(&a);', 'let (at, a) = self.script.pop_front().unwrap();\n            eprintln!("vw dispatch {} {} {:?}", at, self.cycles, a);\n            self.apply(&a);'))
        p=src/SOC
        anchor='half.extend((0..words).map(|i| self.read32(adr.wrapping_add(i * 4))));'
        p.write_bytes(patch_bytes(p.read_bytes(), anchor, anchor+'\n            if let Ok(addrs) = std::env::var("FM1_VW_TRACE_ADDRS") {\n                let bytes: Vec<u8> = addrs.split(",").map(|a| {\n                    self.ram_byte(a.parse::<u32>().expect("diagnostic address")).expect("diagnostic RAM")\n                }).collect();\n                eprintln!("vw state {} {} {} {:?}", self.periph.cycles, adr, words, bytes);\n            }'))
        p=src/a.BENCH_SOURCE;p.write_bytes(a.corrected_bench_bytes(p.read_bytes()))
        diff=subprocess.run(['git','diff','--name-only','-z','HEAD','--'],cwd=src,check=True,capture_output=True,timeout=60)
        (results/'paths.raw').write_bytes(diff.stdout);(results/'paths.stderr.txt').write_bytes(diff.stderr)
        require(sorted(diff.stdout.rstrip(b'\0').split(b'\0'))==sorted(p.encode() for p in BLOBS),'unexpected overlay paths')
        r.run(['git','diff','--check'],src)
        r.run(['git','diff','--',*BLOBS],src,results/'overlay.patch')
        r.run(['rustup','run','1.95.0','cargo','build','--release','--locked','-p','fm1-emu','-p','fm1-live'],src,results/'overlay-cargo.txt',timeout=1800)
        rows={}
        (results/'pins.json').write_text(json.dumps(dict(platform=BASE,author_archive_sha256=ARCHIVE,emulator=r.EMU,cores=a.PINS,overlay_sha256=r.sha(results/'overlay.patch'),executables={p.name:r.sha(p) for p in (emu,live)},scope='read-only DMA-drain observations; not exact fill timestamps or independent QA'),indent=2))
        for arm,pin in a.PINS.items():
            aw,ar=work/arm,results/arm;aw.mkdir();ar.mkdir()
            r.CORES['xenoresonator']=('xenoresonator_core',pin,'xeno','xeno')
            image,identity=r.build_target('xenoresonator',aw,dinghy,tc,ar)
            check_identity(identity,json.loads(z.read(arm+'/xenoresonator-xip.json')))
            addresses=a.diagnostic_layout(aw,ar,tc)
            env=dict(a.trace_env(),FM1_VW_TRACE_ADDRS=','.join(map(str,addresses)))
            for label,args in CASES.items():
                key=a.scripts(*args);a.check_settlement(key)
                prefix=arm+'/'+label
                reference=pcm(z.read(prefix+'-0.wav'))
                require(reference==pcm(z.read(prefix+'-live.wav')),'author PCM pair differs')
                cwd=aw/label;cwd.mkdir();hw=ar/(label+'-headless.wav');hl=ar/(label+'-headless.log');ll=ar/(label+'-live.log')
                r.run([emu,'--bin',image,'--entry','0x02000120','--ms','4500','--keys',key,'--flash-chip','p25q80','--wav',hw,'--quiet'],cwd,hl,env,r.capture_timeout(4500))
                raw=cwd/'bench.raw';metrics=ar/(label+'-live.json')
                r.run([*r.live_args(live,image),'--bench','4500'],cwd,ll,dict(env,FM1_BENCH_KEYS=a.live_keys(key),FM1_BENCH_WAV=str(raw),FM1_BENCH_JSON=str(metrics),FM1_BENCH_FRAMES='panel frames,1000',FM1_BENCH_PANEL='final.ppm'),1200)
                lp=raw.read_bytes();m=json.loads(metrics.read_text());r.check_bench(m,lp)
                require(m['starvedHalves']==0 and pcm(hw.read_bytes())==reference and lp==reference,'instrumentation not PCM-transparent or starvation')
                (ar/(label+'-live.raw')).write_bytes(lp)
                pair={name:readback(log.read_text(errors='strict'),args,FRAMES) for name,log in [('headless',hl),('live',ll)]}
                rows[prefix]=dict(readback=pair,pcm_sha256=hashlib.sha256(reference).hexdigest(),starved_halves=m['starvedHalves'])
                (results/'readback.json').write_text(json.dumps(rows,indent=2))
        require(len(rows)==12,'incomplete numeric matrix')
    print('PASS 12 numeric-state pairs and 24 PCM-transparent instrumented executions; author witness only')


class Tests(unittest.TestCase):
    def log(self,args):
        dispatch='\n'.join(f'vw dispatch {t*1000} {t*1000} {action}' for t,action in expected_dispatch(args))
        n,d,c=args;v=[2,105,d,c,48+n]
        states=[(2799000,v+[0,0,1]),(2801000,v+[1,0,1]),(3800000,v+[0,0,1])]
        return dispatch+'\n'+'\n'.join(f'half 1 ms {cyc}\nvw state {cyc} 100 256 {state}' for cyc,state in states)+'\n'

    def test_matrix(self):
        for args in CASES.values():
            with self.subTest(args=args):
                row=readback(self.log(args),args,768)
                self.assertEqual(row['pre_play']['state']['damping'],args[1])
                self.assertEqual(row['first_playing']['state']['coupling'],args[2])
                self.assertEqual(row['final']['state']['playing'],0)

    def test_negative(self):
        args=CASES['moderate-high'];log=self.log(args)
        for bad in [log.replace('clicks: 27','clicks: 26'),log.replace('2450000','2450001'),log.replace('105, 6, 127','105, 5, 127',1),log.replace('105, 6, 127','105, 6, 126'),log.replace('half 1 ms 2801000','half 1 ms 2801001'),log.replace('[2, 105, 6, 127, 68, 0, 0, 1]\n','[2, 105, 6, 127, 68, 1, 0, 1]\n'),log.replace('vw state 3800000','vw state 3800001')]:
            with self.assertRaises(ValueError):readback(bad,args,768)
        with self.assertRaises(ValueError):readback(log,args,1024)

    def test_identity(self):
        identity = dict(entry='0x2000120', purpose='emulator-only', bytes=58048,
                        xip_sha256='a'*64, elf_sha256='b'*64,
                        segments=[(33554720,54804,4384,33554720,5)])
        reference = json.loads(json.dumps(identity))
        self.assertNotEqual(identity, reference)  # regression: tuple vs JSON list
        check_identity(identity, reference)
        for key,value in [('elf_sha256','c'*64),('xip_sha256','d'*64),
                          ('entry','0x2000124'),('purpose','other'),('bytes',58049),
                          ('segments',[(33554720,54804,4384,33554720,6)]),
                          ('unexpected',True)]:
            with self.subTest(key=key), self.assertRaises(ValueError):
                check_identity(dict(identity,**{key:value}), reference)
        with self.assertRaises(ValueError):
            check_identity({k:v for k,v in identity.items() if k!='elf_sha256'},reference)

    def test_patch(self):
        for nl in ('\n','\r\n'):
            original=('α'+nl+'anchor'+nl).encode()
            self.assertEqual(patch_bytes(original,'anchor','new\nanchor'),('α'+nl+'new'+nl+'anchor'+nl).encode())
        for bad in (b'other',b'anchor anchor',b'anchor\r\nother\n'):
            with self.assertRaises(ValueError):patch_bytes(bad,'anchor','new')


if __name__=='__main__':
    if sys.argv[1:]==['--test']:
        unittest.main(argv=[sys.argv[0]])
    elif len(sys.argv)==3:
        main(Path(sys.argv[1]),Path(sys.argv[2]))
    else:
        raise SystemExit('usage: xeno_alien_readback.py AUTHOR.zip RESULTS | --test')
