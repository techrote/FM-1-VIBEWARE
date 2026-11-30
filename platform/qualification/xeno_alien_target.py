"""Scoped actual Windows FM-1 encoder/PCM witness; no production or flash outputs."""
import array
import hashlib
import json
import math
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import unittest
import xeno_decay_target as old

runner = old.runner
require = old.require
PINS = {'original': old.BASE, 'div8': old.CANDIDATE,
        'div32': '133b82661662ab8f21452349065d0e8ae0549638'}
# Note indices are the application's MIDI48+N mapping, not printed key names.
CASES = {'matched': (3,0,100), 'low': (0,0,127),
         'moderate': (16,6,100), 'moderate-high': (20,6,127)}
FIXTURE = Path(__file__).with_name('xeno_alien_native_fixture.c')
FIXTURE_BLOB = '99e6eef96c024bd84e1b003f5ba6a01eb794b8a3'
ENCODER_MS_PER_DETENT = 8  # pinned fm1-emu quadrature: 4 transitions * 2 ms
ENCODER_SETTLE_MS = 64
PLAY_MS = 2800


def scripts(note,damping,coupling):
    parts = [f'600-700:N{note}']
    parts += [f'{t}-{t+100}:SEQ' for t in range(800,1401,200)]
    if damping:
        parts.append(f'2450:K1:{damping:+d}')
    if coupling != 100:
        parts.append(f'2450:K3:{coupling-100:+d}')
    return ','.join(parts+[f'{PLAY_MS}-{PLAY_MS+100}:PLAY','3700-3800:HOME'])


def check_settlement(keys):
    events = keys.split(',')
    plays = [int(m.group(1)) for event in events
             if (m := re.fullmatch(r'(\d+)-\d+:PLAY',event))]
    require(len(plays)==1,'expected exactly one strike')
    edits = [(int(m.group(1)),abs(int(m.group(2)))) for event in events
             if (m := re.fullmatch(r'(\d+):K[13]:([+-]\d+)',event))]
    if not edits:
        return
    # Conservatively serialize both encoders even when emulator can overlap them.
    latest = max(t for t,_ in edits)
    budget = sum(delta for _,delta in edits)*ENCODER_MS_PER_DETENT
    require(plays[0]-latest>=budget+ENCODER_SETTLE_MS,
            'encoder motion not settled before strike')


def live_keys(keys):
    out = []
    for event in keys.split(','):
        if m := re.fullmatch(r'(\d+)-(\d+):(N(?:[0-9]|1[0-9]|2[0-6])|SEQ|PLAY|HOME)',event):
            start,stop,key = m.groups()
            require(int(start)<int(stop),'invalid duration')
            out += [start+':'+key,stop+':'+key+'^']
        elif m := re.fullmatch(r'(\d+):K([13]):([+-]\d+)',event):
            when,knob,clicks = m.groups()
            delta = int(clicks)
            require(0<abs(delta)<=127,'invalid encoder delta')
            # Exact pinned upstream enc_id: K1=2, K3=4; live queue eN syntax.
            out.append(f'{when}:e{int(knob)+1}:{delta:+d}')
        else:
            raise ValueError('unsupported event: '+event)
    times = [int(x.split(':')[0]) for x in out]
    require(times==sorted(times),'unordered script')
    return ','.join(out)


def mono(raw):
    return [a for a,b in struct.iter_unpack('<hh',raw)]


def native_samples(raw):
    require(len(raw)==44100*45//10*2,'wrong native PCM length')
    a = array.array('h')
    a.frombytes(raw)
    if sys.byteorder!='little':
        a.byteswap()
    return a


def waveform(ref,obs):
    # Previous #46 target exhibited common 0.38538 gain. Attack alignment
    # permits sample offset only, not time warping or independent segment fits.
    ri = next(i for i,x in enumerate(ref) if abs(x)>=86)
    oi = next(i for i,x in enumerate(obs) if abs(x)>=33)
    best = None
    for d in range(-32,33):
        start = ri+d
        if start<0 or start+2048>len(ref) or oi+2048>len(obs):
            continue
        x,y = ref[start:start+2048],obs[oi:oi+2048]
        xx,yy = sum(v*v for v in x),sum(v*v for v in y)
        if xx and yy:
            corr = sum(a*b for a,b in zip(x,y))/math.sqrt(xx*yy)
            if best is None or corr>best[0]:
                best = corr,start
    require(best is not None,'attack alignment unavailable')
    _,start = best
    n = 33075  # 750 ms, before HOME
    require(start+n<=len(ref) and oi+n<=len(obs),'truncated oracle')
    x,y = ref[start:start+n],obs[oi:oi+n]
    xx,yy = sum(v*v for v in x),sum(v*v for v in y)
    xy = sum(a*b for a,b in zip(x,y))
    gain = xy/xx
    corr = xy/math.sqrt(xx*yy)
    residual = max(abs(b-gain*a) for a,b in zip(x,y))
    return dict(native_start=start,target_start=oi,compared_frames=n,gain=gain,
                cosine=corr,max_residual=residual,
                agrees=(0.35<=gain<=0.42 and corr>=0.9999 and residual<=3))


def signal(raw):
    s = mono(raw)
    first = next(i for i,x in enumerate(s) if abs(x)>=33)
    energy = sum(x*x for x in s)
    count = sum(abs(x)>=33 for x in s)
    last = max(i for i,x in enumerate(s) if abs(x)>=33)
    c = 0
    t99 = None
    for i in range(first,len(s)):
        c += s[i]*s[i]
        if c*100>=energy*99:
            t99 = i-first+1
            break
    require(t99 is not None,'energy witness incomplete')
    return dict(support=count,span_frames=last-first+1,energy=energy,t99_frames=t99,
                support_after_100ms=sum(abs(x)>=33 for x in s[first+4410:]))


def native_exe(work,results):
    require(runner.run(['git','rev-parse','HEAD:platform/qualification/xeno_alien_native_fixture.c'],runner.ROOT)==FIXTURE_BLOB,
            'SYNTH fixture identity mismatch')
    runner.run(['git','diff','--exit-code','--',FIXTURE],runner.ROOT)
    src = work/'xenoresonator core'/'instruments/xenoresonator'
    wrapper = work/'binary_fixture.c'
    wrapper.write_text('#include <fcntl.h>\n#include <io.h>\n#include <stdio.h>\n'
                       '#define main fixture_main\n#include "xeno_alien_native_fixture.c"\n'
                       '#undef main\nint main(int argc,char **argv) {'
                       'if (_setmode(_fileno(stdout), _O_BINARY) == -1) return 2;'
                       'return fixture_main(argc,argv);}\n')
    exe = work/'native.exe'
    runner.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                '-I'+str(src),'-I'+str(runner.HERE),'-I'+str(FIXTURE.parent),
                src/'xeno.c',wrapper,'-o',exe],work,results/'native-build.txt')
    return exe



def phase_row(raw, log):
    halves = [(int(ms), int(cyc)) for ms,cyc in re.findall(r'^half (\d+) ms (\d+)\s*$', log, re.M)]
    samples = [i for i,(a,b) in enumerate(struct.iter_unpack('<hh',raw)) if a or b]
    if not halves or not samples or len(raw)%4:
        raise ValueError('missing DMA trace or active PCM')
    if any(b[1]<=a[1] for a,b in zip(halves,halves[1:])):
        raise ValueError('nonmonotonic DMA trace')
    frames = len(raw)//4
    first,last = samples[0],samples[-1]
    width = frames//len(halves) if frames%len(halves)==0 else None
    return dict(frames=frames,halves=len(halves),first=first,last=last,
                first_half=halves[0],last_half=halves[-1],
                inferred_frames_per_half=width,
                first_active_half=halves[first//width] if width==256 else None,
                extent_sha256=hashlib.sha256(raw[first*4:(last+1)*4]).hexdigest(),
                trace_sha256=hashlib.sha256(repr(halves).encode()).hexdigest())


def trace_env():
    # Both pinned frontends use FM1_AUDIO_TRACE in Soc.advance; the live
    # checkpoint stream is supplementary, not an exact PLAY-application trace.
    return dict(runner.clean_env(), FM1_AUDIO_TRACE='1', FM1_BENCH_TRACE='1')


def phase_repeat(work, results, live, image, keys, h, l, ref):
    label = 'low-live-repeat'
    cwd = work/label
    cwd.mkdir()
    raw = cwd/'bench.raw'
    metrics = results/(label+'.json')
    log = results/(label+'.log')
    env = dict(trace_env(), FM1_BENCH_KEYS=live_keys(keys), FM1_BENCH_WAV=str(raw),
               FM1_BENCH_JSON=str(metrics), FM1_BENCH_FRAMES='panel frames,1000',
               FM1_BENCH_PANEL='final.ppm')
    runner.run([*runner.live_args(live,image),'--bench','4500'],cwd,log,env,300)
    pcm = raw.read_bytes()
    m = json.loads(metrics.read_text())
    runner.check_bench(m,pcm)
    require(m['starvedHalves']==0,'repeat live starvation')
    old.measure(pcm)
    with old.wave.open(str(results/(label+'.wav')),'wb') as f:
        f.setparams((2,2,44100,0,'NONE','not compressed'))
        f.writeframes(pcm)
    panels = [cwd/'panel frames'/f'{i:06}.ppm' for i in range(5)] + [cwd/'final.ppm']
    panel_hashes = [runner.panel_digest(p) for p in panels]
    require(panel_hashes[0]!=panel_hashes[2] and panel_hashes[3]!=panel_hashes[-1],
            'repeat panel lifecycle did not visibly change')
    captures = {'headless0': (h,'low-0'), 'headless1': (old.read_wav(results/'low-1.wav'),'low-1'),
                'live0': (l,'low-live'), 'live1': (pcm,label)}
    rows = {k: phase_row(v,(results/(name+'.log')).read_text(errors='replace'))
            for k,(v,name) in captures.items()}
    oracle = waveform(ref,mono(pcm))
    (results/'low-phase.json').write_text(json.dumps(dict(
        rows=rows,headless_live_exact=(h==l),live_repeat_exact=(l==pcm),
        headless_repeat_exact=(h==captures['headless1'][0]),
        repeat_oracle=oracle,repeat_metrics=m,repeat_panel_sha256=panel_hashes,
        interpretation='DMA drain checkpoints, not exact input application or numeric readback; no timing waiver'),indent=2))
    require(oracle['agrees'],'repeat applied-state PCM oracle mismatch')
    require(l==pcm,'live PCM repeat mismatch')



# Diagnostic-only overlay on disposable pinned emulator source. Never satisfy
# the unmodified PCM acceptance gate with these instrumented executables.
STATE_FIELDS = ('material','excitation','damping','coupling','note','playing','morph','initialized')
LAYOUT_MEMBERS = ('target.core.material','target.core.excitation','target.core.damping',
                  'target.core.coupling','note','playing','target.perf.morph.active','initialized')


def replace_once(source, before, after):
    require(source.count(before)==1,'diagnostic source anchor drift')
    return source.replace(before,after,1)


def layout_addresses(ir, symbols):
    m = re.search(r'@vw_layout\s*=[^\n]*?\[9 x i32\]\s*\[([^\]]+)\]',ir)
    require(m is not None,'target layout IR missing')
    values = [int(x) for x in re.findall(r'\bi32 (\d+)\b',m.group(1))]
    require(len(values)==9,'target layout count')
    size, *offsets = values
    matches = re.findall(r'^runtime\s+[bBdD]\s+([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s*
    require(os.name=='nt','Windows target witness required')
    results=results.resolve()
    results.mkdir()
    (results/'pins.json').write_text(json.dumps(dict(
        platform=runner.run(['git','rev-parse','HEAD'],runner.ROOT),cores=PINS,
        emulator=runner.EMU,dinghy=runner.DINGHY,compiler_archive_sha256=runner.TC,
        native_fixture_blob=FIXTURE_BLOB,cases=CASES,
        encoder_ms_per_detent=ENCODER_MS_PER_DETENT,settle_ms=ENCODER_SETTLE_MS,play_ms=PLAY_MS,
        numeric_target_readback='NOT RUN; PCM does not uniquely identify integer controls',
        scope='Windows virtual only; independent/physical acceptance pending'),indent=2))
    old.live_keys=live_keys
    rows={}
    with tempfile.TemporaryDirectory(prefix='VIBEWARE Alien target ') as d:
        work=Path(d).resolve()
        dinghy,tc,emu,live=runner.prepare(work,results)
        for arm,pin in PINS.items():
            aw,ar=work/arm,results/arm
            aw.mkdir();ar.mkdir()
            runner.CORES['xenoresonator']=('xenoresonator_core',pin,'xeno','xeno')
            image,identity=runner.build_target('xenoresonator',aw,dinghy,tc,ar)
            exe=native_exe(aw,ar)
            rows[arm]=dict(identity=identity,cases={})
            for label in ('low','matched','moderate','moderate-high'):
                # Fail first on the previously failing original low journey.
                index=list(CASES).index(label)
                args=CASES[label]
                native=subprocess.check_output([str(exe),'1',str(index)],cwd=aw,timeout=60)
                repeat=subprocess.check_output([str(exe),'257',str(index)],cwd=aw,timeout=60)
                require(native==repeat,'native block partition mismatch')
                ref=native_samples(native)
                (ar/(label+'-native.raw')).write_bytes(native)
                keys=scripts(*args)
                check_settlement(keys)
                narrow = arm=='original' and label=='low'
                if narrow:
                    clean = runner.clean_env
                    try:
                        runner.clean_env = lambda: dict(clean(),FM1_AUDIO_TRACE='1',FM1_BENCH_TRACE='1')
                        receipt=old.capture(aw,ar,emu,live,image,label,keys)
                    finally:
                        runner.clean_env = clean
                else:
                    receipt=old.capture(aw,ar,emu,live,image,label,keys)
                h=old.read_wav(ar/(label+'-0.wav'))
                l=old.read_wav(ar/(label+'-live.wav'))
                fits=dict(headless=waveform(ref,mono(h)),live=waveform(ref,mono(l)))
                row=dict(capture=receipt,live_script=live_keys(keys),
                         native_sha256=hashlib.sha256(native).hexdigest(),oracle=fits,
                         signal=signal(h),live_exact=(h==l))
                (ar/(label+'-analysis.json')).write_text(json.dumps(row,indent=2))
                rows[arm]['cases'][label]=row
                if narrow:
                    phase_repeat(aw,ar,live,image,keys,h,l,ref)
                    if h!=l:
                        dispatch_readback_probe(work,aw,ar,tc,image,keys,h,l)
                require(h==l,'headless/live PCM mismatch')
                require(all(x['agrees'] for x in fits.values()),'applied-state PCM oracle mismatch')
    require(len({row['identity']['xip_sha256'] for row in rows.values()})==len(PINS),
            'target executable aliases')
    paired={}
    for label in CASES:
        a,b,c=[rows[arm]['cases'][label] for arm in PINS]
        metrics=[x['signal'] for x in (a,b,c)]
        improved=all(metrics[2][k]>metrics[0][k] and metrics[2][k]>metrics[1][k]
                     for k in ('support','span_frames','energy'))
        paired[label]=dict(original=metrics[0],div8=metrics[1],div32=metrics[2],
                           scoped_positive=improved,disposition='positive' if improved else 'adverse or mixed',
                           steady_realtime=[x['capture']['metrics']['steadyRealtime'] for x in (a,b,c)])
    (results/'paired.json').write_text(json.dumps(dict(rows=rows,paired=paired,
        scope='technical virtual witness; exact numeric readback NOT RUN; adverse moderate cases retained; QA and owner disposition pending'),indent=2))
    print(json.dumps(paired,indent=2))
    for label in ('matched','low'):
        old.compare(rows['original']['cases'][label]['capture']['headless'],
                    rows['div32']['cases'][label]['capture']['headless'])
        require(paired[label]['scoped_positive'],'intended low-damping improvement absent: '+label)


class Tests(unittest.TestCase):
    def test_encoder(self):
        self.assertEqual(live_keys('600-700:N20,2450:K1:+6,2450:K3:+27,2600-2700:PLAY'),
                         '600:N20,700:N20^,2450:e2:+6,2450:e4:+27,2600:PLAY,2700:PLAY^')
        self.assertEqual(live_keys('2450:K3:-27'),'2450:e4:-27')
        for bad in ('1-2:K1','2:K2:+1','2:K3:+0','2-1:PLAY','2:K3:+128','3:K1:+6,2:K3:+27'):
            with self.assertRaises(ValueError):
                live_keys(bad)
    def test_cases(self):
        for label,args in CASES.items():
            s=scripts(*args)
            self.assertIn('3700-3800:HOME',s)
            self.assertIn('2800:PLAY',live_keys(s))
            check_settlement(s)
            self.assertEqual('2450:K1:' in s,args[1]!=0)
            self.assertEqual('2450:K3:' in s,args[2]!=100)
    def test_settlement(self):
        for keys in (scripts(0,0,127).replace('2800-2900','2600-2700'),
                     scripts(20,6,127).replace('2800-2900','2777-2877'),
                     '2800-2900:PLAY,2850:K3:+1',
                     '2450:K3:+27', '2450:K3:+27,2800-2900:PLAY,3000-3100:PLAY'):
            with self.assertRaises(ValueError):
                check_settlement(keys)
        check_settlement('2450:K1:+6,2450:K3:+27,2778-2878:PLAY')
    def test_phase(self):
        x=bytes(256*4)+struct.pack('<hh',2,2)+bytes(255*4)
        t='half 10 ms 1000\nhalf 16 ms 1600\n'
        a=phase_row(x,t)
        self.assertEqual((a['first'],a['first_active_half']),(256,(16,1600)))
        self.assertIsNone(phase_row(x,t+'half 22 ms 2200\n')['first_active_half'])
        for bad in ('','half 10 ms 1000\nhalf 16 ms 999\n'):
            with self.assertRaises(ValueError):
                phase_row(x,bad)
        with self.assertRaises(ValueError):
            phase_row(bytes(len(x)),t)

    def test_diagnostic_layout(self):
        ir='@vw_layout = constant [9 x i32] [i32 100, i32 1, i32 2, i32 3, i32 4, i32 5, i32 6, i32 7, i32 8]'
        syms='runtime b 1c08000 64'
        self.assertEqual(layout_addresses(ir,syms),[0x01c08000+i for i in range(1,9)])
        for bad in ('runtime b 2000000 64','runtime b 1c08000 63','',syms+'\n'+syms):
            with self.assertRaises(ValueError):
                layout_addresses(ir,bad)
        self.assertEqual(replace_once('abc','b','B'),'aBc')
        with self.assertRaises(ValueError):
            replace_once('aaa','a','b')

    def test_oracle(self):
        ref=[0]*100+[int(3000*math.sin(i*0.17)*math.exp(-i/6000)) for i in range(40000)]
        obs=[0]*500+[round(0.38538*x) for x in ref[100:]]
        self.assertTrue(waveform(ref,obs)['agrees'])
        obs[2000]+=1000
        self.assertFalse(waveform(ref,obs)['agrees'])


if __name__=='__main__':
    if sys.argv[1:]==['--test']:
        unittest.main(argv=[sys.argv[0]])
    elif len(sys.argv)==2:
        main(Path(sys.argv[1]))
    else:
        raise SystemExit('usage: xeno_alien_target.py RESULTS | --test')
,
                         symbols,re.M)
    require(len(matches)==1,'exact runtime ELF symbol missing/ambiguous')
    base, sym_size = (int(x,16) for x in matches[0])
    require(size==sym_size and 0x01c08000<=base<base+size<=0x01c20000,
            'runtime outside pinned linker data/BSS or layout mismatch')
    require(len(set(offsets))==len(STATE_FIELDS) and all(0<=x<size for x in offsets),
            'invalid state offsets')
    return [base+x for x in offsets]


def diagnostic_layout(aw, ar, tc):
    src = aw/'xenoresonator core'/'instruments/xenoresonator'
    probe = aw/'layout.c'
    probe.write_text('#include <stddef.h>\n#include "xeno_panel_runtime.h"\n'
                     'const unsigned vw_layout[] = {sizeof(XenoPanelRuntime),'
                     +','.join('offsetof(XenoPanelRuntime,'+m+')' for m in LAYOUT_MEMBERS)
                     +'};\n')
    ir = ar/'diagnostic-layout.ll'
    runner.run([tc/'clang.exe','-target','pi32v2','-mcpu=ac791n','-ffreestanding',
                '-I'+str(src),'-I'+str(runner.HERE),'-I'+str(runner.HERE/'include'),
                '-S','-emit-llvm',probe,'-o',ir],aw,ar/'diagnostic-layout-build.txt')
    nm = runner.run([tc/'llvm-nm.exe','--format=posix','--print-size',aw/'xenoresonator.elf'],
                    aw,ar/'diagnostic-symbols.txt')
    addresses = layout_addresses(ir.read_text(),nm)
    (ar/'diagnostic-addresses.json').write_text(json.dumps(dict(zip(STATE_FIELDS,addresses)),indent=2))
    return addresses


def diagnostic_rows(log):
    dispatch = [(int(a),int(b),c) for a,b,c in re.findall(r'^vw dispatch (\d+) (\d+) (.+)
    require(os.name=='nt','Windows target witness required')
    results=results.resolve()
    results.mkdir()
    (results/'pins.json').write_text(json.dumps(dict(
        platform=runner.run(['git','rev-parse','HEAD'],runner.ROOT),cores=PINS,
        emulator=runner.EMU,dinghy=runner.DINGHY,compiler_archive_sha256=runner.TC,
        native_fixture_blob=FIXTURE_BLOB,cases=CASES,
        encoder_ms_per_detent=ENCODER_MS_PER_DETENT,settle_ms=ENCODER_SETTLE_MS,play_ms=PLAY_MS,
        numeric_target_readback='NOT RUN; PCM does not uniquely identify integer controls',
        scope='Windows virtual only; independent/physical acceptance pending'),indent=2))
    old.live_keys=live_keys
    rows={}
    with tempfile.TemporaryDirectory(prefix='VIBEWARE Alien target ') as d:
        work=Path(d).resolve()
        dinghy,tc,emu,live=runner.prepare(work,results)
        for arm,pin in PINS.items():
            aw,ar=work/arm,results/arm
            aw.mkdir();ar.mkdir()
            runner.CORES['xenoresonator']=('xenoresonator_core',pin,'xeno','xeno')
            image,identity=runner.build_target('xenoresonator',aw,dinghy,tc,ar)
            exe=native_exe(aw,ar)
            rows[arm]=dict(identity=identity,cases={})
            for label in ('low','matched','moderate','moderate-high'):
                # Fail first on the previously failing original low journey.
                index=list(CASES).index(label)
                args=CASES[label]
                native=subprocess.check_output([str(exe),'1',str(index)],cwd=aw,timeout=60)
                repeat=subprocess.check_output([str(exe),'257',str(index)],cwd=aw,timeout=60)
                require(native==repeat,'native block partition mismatch')
                ref=native_samples(native)
                (ar/(label+'-native.raw')).write_bytes(native)
                keys=scripts(*args)
                check_settlement(keys)
                narrow = arm=='original' and label=='low'
                if narrow:
                    clean = runner.clean_env
                    try:
                        runner.clean_env = lambda: dict(clean(),FM1_AUDIO_TRACE='1',FM1_BENCH_TRACE='1')
                        receipt=old.capture(aw,ar,emu,live,image,label,keys)
                    finally:
                        runner.clean_env = clean
                else:
                    receipt=old.capture(aw,ar,emu,live,image,label,keys)
                h=old.read_wav(ar/(label+'-0.wav'))
                l=old.read_wav(ar/(label+'-live.wav'))
                fits=dict(headless=waveform(ref,mono(h)),live=waveform(ref,mono(l)))
                row=dict(capture=receipt,live_script=live_keys(keys),
                         native_sha256=hashlib.sha256(native).hexdigest(),oracle=fits,
                         signal=signal(h),live_exact=(h==l))
                (ar/(label+'-analysis.json')).write_text(json.dumps(row,indent=2))
                rows[arm]['cases'][label]=row
                if narrow:
                    phase_repeat(aw,ar,live,image,keys,h,l,ref)
                require(h==l,'headless/live PCM mismatch')
                require(all(x['agrees'] for x in fits.values()),'applied-state PCM oracle mismatch')
    require(len({row['identity']['xip_sha256'] for row in rows.values()})==len(PINS),
            'target executable aliases')
    paired={}
    for label in CASES:
        a,b,c=[rows[arm]['cases'][label] for arm in PINS]
        metrics=[x['signal'] for x in (a,b,c)]
        improved=all(metrics[2][k]>metrics[0][k] and metrics[2][k]>metrics[1][k]
                     for k in ('support','span_frames','energy'))
        paired[label]=dict(original=metrics[0],div8=metrics[1],div32=metrics[2],
                           scoped_positive=improved,disposition='positive' if improved else 'adverse or mixed',
                           steady_realtime=[x['capture']['metrics']['steadyRealtime'] for x in (a,b,c)])
    (results/'paired.json').write_text(json.dumps(dict(rows=rows,paired=paired,
        scope='technical virtual witness; exact numeric readback NOT RUN; adverse moderate cases retained; QA and owner disposition pending'),indent=2))
    print(json.dumps(paired,indent=2))
    for label in ('matched','low'):
        old.compare(rows['original']['cases'][label]['capture']['headless'],
                    rows['div32']['cases'][label]['capture']['headless'])
        require(paired[label]['scoped_positive'],'intended low-damping improvement absent: '+label)


class Tests(unittest.TestCase):
    def test_encoder(self):
        self.assertEqual(live_keys('600-700:N20,2450:K1:+6,2450:K3:+27,2600-2700:PLAY'),
                         '600:N20,700:N20^,2450:e2:+6,2450:e4:+27,2600:PLAY,2700:PLAY^')
        self.assertEqual(live_keys('2450:K3:-27'),'2450:e4:-27')
        for bad in ('1-2:K1','2:K2:+1','2:K3:+0','2-1:PLAY','2:K3:+128','3:K1:+6,2:K3:+27'):
            with self.assertRaises(ValueError):
                live_keys(bad)
    def test_cases(self):
        for label,args in CASES.items():
            s=scripts(*args)
            self.assertIn('3700-3800:HOME',s)
            self.assertIn('2800:PLAY',live_keys(s))
            check_settlement(s)
            self.assertEqual('2450:K1:' in s,args[1]!=0)
            self.assertEqual('2450:K3:' in s,args[2]!=100)
    def test_settlement(self):
        for keys in (scripts(0,0,127).replace('2800-2900','2600-2700'),
                     scripts(20,6,127).replace('2800-2900','2777-2877'),
                     '2800-2900:PLAY,2850:K3:+1',
                     '2450:K3:+27', '2450:K3:+27,2800-2900:PLAY,3000-3100:PLAY'):
            with self.assertRaises(ValueError):
                check_settlement(keys)
        check_settlement('2450:K1:+6,2450:K3:+27,2778-2878:PLAY')
    def test_phase(self):
        x=bytes(256*4)+struct.pack('<hh',2,2)+bytes(255*4)
        t='half 10 ms 1000\nhalf 16 ms 1600\n'
        a=phase_row(x,t)
        self.assertEqual((a['first'],a['first_active_half']),(256,(16,1600)))
        self.assertIsNone(phase_row(x,t+'half 22 ms 2200\n')['first_active_half'])
        for bad in ('','half 10 ms 1000\nhalf 16 ms 999\n'):
            with self.assertRaises(ValueError):
                phase_row(x,bad)
        with self.assertRaises(ValueError):
            phase_row(bytes(len(x)),t)

    def test_oracle(self):
        ref=[0]*100+[int(3000*math.sin(i*0.17)*math.exp(-i/6000)) for i in range(40000)]
        obs=[0]*500+[round(0.38538*x) for x in ref[100:]]
        self.assertTrue(waveform(ref,obs)['agrees'])
        obs[2000]+=1000
        self.assertFalse(waveform(ref,obs)['agrees'])


if __name__=='__main__':
    if sys.argv[1:]==['--test']:
        unittest.main(argv=[sys.argv[0]])
    elif len(sys.argv)==2:
        main(Path(sys.argv[1]))
    else:
        raise SystemExit('usage: xeno_alien_target.py RESULTS | --test')
,log,re.M)]
    states = [(int(c),int(a),int(n),json.loads(v)) for c,a,n,v in
              re.findall(r'^vw state (\d+) (\d+) (\d+) (\[[^\n]+\])
    require(os.name=='nt','Windows target witness required')
    results=results.resolve()
    results.mkdir()
    (results/'pins.json').write_text(json.dumps(dict(
        platform=runner.run(['git','rev-parse','HEAD'],runner.ROOT),cores=PINS,
        emulator=runner.EMU,dinghy=runner.DINGHY,compiler_archive_sha256=runner.TC,
        native_fixture_blob=FIXTURE_BLOB,cases=CASES,
        encoder_ms_per_detent=ENCODER_MS_PER_DETENT,settle_ms=ENCODER_SETTLE_MS,play_ms=PLAY_MS,
        numeric_target_readback='NOT RUN; PCM does not uniquely identify integer controls',
        scope='Windows virtual only; independent/physical acceptance pending'),indent=2))
    old.live_keys=live_keys
    rows={}
    with tempfile.TemporaryDirectory(prefix='VIBEWARE Alien target ') as d:
        work=Path(d).resolve()
        dinghy,tc,emu,live=runner.prepare(work,results)
        for arm,pin in PINS.items():
            aw,ar=work/arm,results/arm
            aw.mkdir();ar.mkdir()
            runner.CORES['xenoresonator']=('xenoresonator_core',pin,'xeno','xeno')
            image,identity=runner.build_target('xenoresonator',aw,dinghy,tc,ar)
            exe=native_exe(aw,ar)
            rows[arm]=dict(identity=identity,cases={})
            for label in ('low','matched','moderate','moderate-high'):
                # Fail first on the previously failing original low journey.
                index=list(CASES).index(label)
                args=CASES[label]
                native=subprocess.check_output([str(exe),'1',str(index)],cwd=aw,timeout=60)
                repeat=subprocess.check_output([str(exe),'257',str(index)],cwd=aw,timeout=60)
                require(native==repeat,'native block partition mismatch')
                ref=native_samples(native)
                (ar/(label+'-native.raw')).write_bytes(native)
                keys=scripts(*args)
                check_settlement(keys)
                narrow = arm=='original' and label=='low'
                if narrow:
                    clean = runner.clean_env
                    try:
                        runner.clean_env = lambda: dict(clean(),FM1_AUDIO_TRACE='1',FM1_BENCH_TRACE='1')
                        receipt=old.capture(aw,ar,emu,live,image,label,keys)
                    finally:
                        runner.clean_env = clean
                else:
                    receipt=old.capture(aw,ar,emu,live,image,label,keys)
                h=old.read_wav(ar/(label+'-0.wav'))
                l=old.read_wav(ar/(label+'-live.wav'))
                fits=dict(headless=waveform(ref,mono(h)),live=waveform(ref,mono(l)))
                row=dict(capture=receipt,live_script=live_keys(keys),
                         native_sha256=hashlib.sha256(native).hexdigest(),oracle=fits,
                         signal=signal(h),live_exact=(h==l))
                (ar/(label+'-analysis.json')).write_text(json.dumps(row,indent=2))
                rows[arm]['cases'][label]=row
                if narrow:
                    phase_repeat(aw,ar,live,image,keys,h,l,ref)
                require(h==l,'headless/live PCM mismatch')
                require(all(x['agrees'] for x in fits.values()),'applied-state PCM oracle mismatch')
    require(len({row['identity']['xip_sha256'] for row in rows.values()})==len(PINS),
            'target executable aliases')
    paired={}
    for label in CASES:
        a,b,c=[rows[arm]['cases'][label] for arm in PINS]
        metrics=[x['signal'] for x in (a,b,c)]
        improved=all(metrics[2][k]>metrics[0][k] and metrics[2][k]>metrics[1][k]
                     for k in ('support','span_frames','energy'))
        paired[label]=dict(original=metrics[0],div8=metrics[1],div32=metrics[2],
                           scoped_positive=improved,disposition='positive' if improved else 'adverse or mixed',
                           steady_realtime=[x['capture']['metrics']['steadyRealtime'] for x in (a,b,c)])
    (results/'paired.json').write_text(json.dumps(dict(rows=rows,paired=paired,
        scope='technical virtual witness; exact numeric readback NOT RUN; adverse moderate cases retained; QA and owner disposition pending'),indent=2))
    print(json.dumps(paired,indent=2))
    for label in ('matched','low'):
        old.compare(rows['original']['cases'][label]['capture']['headless'],
                    rows['div32']['cases'][label]['capture']['headless'])
        require(paired[label]['scoped_positive'],'intended low-damping improvement absent: '+label)


class Tests(unittest.TestCase):
    def test_encoder(self):
        self.assertEqual(live_keys('600-700:N20,2450:K1:+6,2450:K3:+27,2600-2700:PLAY'),
                         '600:N20,700:N20^,2450:e2:+6,2450:e4:+27,2600:PLAY,2700:PLAY^')
        self.assertEqual(live_keys('2450:K3:-27'),'2450:e4:-27')
        for bad in ('1-2:K1','2:K2:+1','2:K3:+0','2-1:PLAY','2:K3:+128','3:K1:+6,2:K3:+27'):
            with self.assertRaises(ValueError):
                live_keys(bad)
    def test_cases(self):
        for label,args in CASES.items():
            s=scripts(*args)
            self.assertIn('3700-3800:HOME',s)
            self.assertIn('2800:PLAY',live_keys(s))
            check_settlement(s)
            self.assertEqual('2450:K1:' in s,args[1]!=0)
            self.assertEqual('2450:K3:' in s,args[2]!=100)
    def test_settlement(self):
        for keys in (scripts(0,0,127).replace('2800-2900','2600-2700'),
                     scripts(20,6,127).replace('2800-2900','2777-2877'),
                     '2800-2900:PLAY,2850:K3:+1',
                     '2450:K3:+27', '2450:K3:+27,2800-2900:PLAY,3000-3100:PLAY'):
            with self.assertRaises(ValueError):
                check_settlement(keys)
        check_settlement('2450:K1:+6,2450:K3:+27,2778-2878:PLAY')
    def test_phase(self):
        x=bytes(256*4)+struct.pack('<hh',2,2)+bytes(255*4)
        t='half 10 ms 1000\nhalf 16 ms 1600\n'
        a=phase_row(x,t)
        self.assertEqual((a['first'],a['first_active_half']),(256,(16,1600)))
        self.assertIsNone(phase_row(x,t+'half 22 ms 2200\n')['first_active_half'])
        for bad in ('','half 10 ms 1000\nhalf 16 ms 999\n'):
            with self.assertRaises(ValueError):
                phase_row(x,bad)
        with self.assertRaises(ValueError):
            phase_row(bytes(len(x)),t)

    def test_oracle(self):
        ref=[0]*100+[int(3000*math.sin(i*0.17)*math.exp(-i/6000)) for i in range(40000)]
        obs=[0]*500+[round(0.38538*x) for x in ref[100:]]
        self.assertTrue(waveform(ref,obs)['agrees'])
        obs[2000]+=1000
        self.assertFalse(waveform(ref,obs)['agrees'])


if __name__=='__main__':
    if sys.argv[1:]==['--test']:
        unittest.main(argv=[sys.argv[0]])
    elif len(sys.argv)==2:
        main(Path(sys.argv[1]))
    else:
        raise SystemExit('usage: xeno_alien_target.py RESULTS | --test')
,log,re.M)]
    drains = [int(c) for c in re.findall(r'^half \d+ ms (\d+)\s*
    require(os.name=='nt','Windows target witness required')
    results=results.resolve()
    results.mkdir()
    (results/'pins.json').write_text(json.dumps(dict(
        platform=runner.run(['git','rev-parse','HEAD'],runner.ROOT),cores=PINS,
        emulator=runner.EMU,dinghy=runner.DINGHY,compiler_archive_sha256=runner.TC,
        native_fixture_blob=FIXTURE_BLOB,cases=CASES,
        encoder_ms_per_detent=ENCODER_MS_PER_DETENT,settle_ms=ENCODER_SETTLE_MS,play_ms=PLAY_MS,
        numeric_target_readback='NOT RUN; PCM does not uniquely identify integer controls',
        scope='Windows virtual only; independent/physical acceptance pending'),indent=2))
    old.live_keys=live_keys
    rows={}
    with tempfile.TemporaryDirectory(prefix='VIBEWARE Alien target ') as d:
        work=Path(d).resolve()
        dinghy,tc,emu,live=runner.prepare(work,results)
        for arm,pin in PINS.items():
            aw,ar=work/arm,results/arm
            aw.mkdir();ar.mkdir()
            runner.CORES['xenoresonator']=('xenoresonator_core',pin,'xeno','xeno')
            image,identity=runner.build_target('xenoresonator',aw,dinghy,tc,ar)
            exe=native_exe(aw,ar)
            rows[arm]=dict(identity=identity,cases={})
            for label in ('low','matched','moderate','moderate-high'):
                # Fail first on the previously failing original low journey.
                index=list(CASES).index(label)
                args=CASES[label]
                native=subprocess.check_output([str(exe),'1',str(index)],cwd=aw,timeout=60)
                repeat=subprocess.check_output([str(exe),'257',str(index)],cwd=aw,timeout=60)
                require(native==repeat,'native block partition mismatch')
                ref=native_samples(native)
                (ar/(label+'-native.raw')).write_bytes(native)
                keys=scripts(*args)
                check_settlement(keys)
                narrow = arm=='original' and label=='low'
                if narrow:
                    clean = runner.clean_env
                    try:
                        runner.clean_env = lambda: dict(clean(),FM1_AUDIO_TRACE='1',FM1_BENCH_TRACE='1')
                        receipt=old.capture(aw,ar,emu,live,image,label,keys)
                    finally:
                        runner.clean_env = clean
                else:
                    receipt=old.capture(aw,ar,emu,live,image,label,keys)
                h=old.read_wav(ar/(label+'-0.wav'))
                l=old.read_wav(ar/(label+'-live.wav'))
                fits=dict(headless=waveform(ref,mono(h)),live=waveform(ref,mono(l)))
                row=dict(capture=receipt,live_script=live_keys(keys),
                         native_sha256=hashlib.sha256(native).hexdigest(),oracle=fits,
                         signal=signal(h),live_exact=(h==l))
                (ar/(label+'-analysis.json')).write_text(json.dumps(row,indent=2))
                rows[arm]['cases'][label]=row
                if narrow:
                    phase_repeat(aw,ar,live,image,keys,h,l,ref)
                require(h==l,'headless/live PCM mismatch')
                require(all(x['agrees'] for x in fits.values()),'applied-state PCM oracle mismatch')
    require(len({row['identity']['xip_sha256'] for row in rows.values()})==len(PINS),
            'target executable aliases')
    paired={}
    for label in CASES:
        a,b,c=[rows[arm]['cases'][label] for arm in PINS]
        metrics=[x['signal'] for x in (a,b,c)]
        improved=all(metrics[2][k]>metrics[0][k] and metrics[2][k]>metrics[1][k]
                     for k in ('support','span_frames','energy'))
        paired[label]=dict(original=metrics[0],div8=metrics[1],div32=metrics[2],
                           scoped_positive=improved,disposition='positive' if improved else 'adverse or mixed',
                           steady_realtime=[x['capture']['metrics']['steadyRealtime'] for x in (a,b,c)])
    (results/'paired.json').write_text(json.dumps(dict(rows=rows,paired=paired,
        scope='technical virtual witness; exact numeric readback NOT RUN; adverse moderate cases retained; QA and owner disposition pending'),indent=2))
    print(json.dumps(paired,indent=2))
    for label in ('matched','low'):
        old.compare(rows['original']['cases'][label]['capture']['headless'],
                    rows['div32']['cases'][label]['capture']['headless'])
        require(paired[label]['scoped_positive'],'intended low-damping improvement absent: '+label)


class Tests(unittest.TestCase):
    def test_encoder(self):
        self.assertEqual(live_keys('600-700:N20,2450:K1:+6,2450:K3:+27,2600-2700:PLAY'),
                         '600:N20,700:N20^,2450:e2:+6,2450:e4:+27,2600:PLAY,2700:PLAY^')
        self.assertEqual(live_keys('2450:K3:-27'),'2450:e4:-27')
        for bad in ('1-2:K1','2:K2:+1','2:K3:+0','2-1:PLAY','2:K3:+128','3:K1:+6,2:K3:+27'):
            with self.assertRaises(ValueError):
                live_keys(bad)
    def test_cases(self):
        for label,args in CASES.items():
            s=scripts(*args)
            self.assertIn('3700-3800:HOME',s)
            self.assertIn('2800:PLAY',live_keys(s))
            check_settlement(s)
            self.assertEqual('2450:K1:' in s,args[1]!=0)
            self.assertEqual('2450:K3:' in s,args[2]!=100)
    def test_settlement(self):
        for keys in (scripts(0,0,127).replace('2800-2900','2600-2700'),
                     scripts(20,6,127).replace('2800-2900','2777-2877'),
                     '2800-2900:PLAY,2850:K3:+1',
                     '2450:K3:+27', '2450:K3:+27,2800-2900:PLAY,3000-3100:PLAY'):
            with self.assertRaises(ValueError):
                check_settlement(keys)
        check_settlement('2450:K1:+6,2450:K3:+27,2778-2878:PLAY')
    def test_phase(self):
        x=bytes(256*4)+struct.pack('<hh',2,2)+bytes(255*4)
        t='half 10 ms 1000\nhalf 16 ms 1600\n'
        a=phase_row(x,t)
        self.assertEqual((a['first'],a['first_active_half']),(256,(16,1600)))
        self.assertIsNone(phase_row(x,t+'half 22 ms 2200\n')['first_active_half'])
        for bad in ('','half 10 ms 1000\nhalf 16 ms 999\n'):
            with self.assertRaises(ValueError):
                phase_row(x,bad)
        with self.assertRaises(ValueError):
            phase_row(bytes(len(x)),t)

    def test_oracle(self):
        ref=[0]*100+[int(3000*math.sin(i*0.17)*math.exp(-i/6000)) for i in range(40000)]
        obs=[0]*500+[round(0.38538*x) for x in ref[100:]]
        self.assertTrue(waveform(ref,obs)['agrees'])
        obs[2000]+=1000
        self.assertFalse(waveform(ref,obs)['agrees'])


if __name__=='__main__':
    if sys.argv[1:]==['--test']:
        unittest.main(argv=[sys.argv[0]])
    elif len(sys.argv)==2:
        main(Path(sys.argv[1]))
    else:
        raise SystemExit('usage: xeno_alien_target.py RESULTS | --test')
,log,re.M)]
    require(len(dispatch)==15 and all(b>=a for a,b,_ in dispatch),'incomplete/early input dispatch')
    require(all(a[0]<=b[0] and a[1]<=b[1] for a,b in zip(dispatch,dispatch[1:])),
            'nonmonotonic input dispatch')
    require(len(states)>0 and [x[0] for x in states]==drains and
            all(a<b for a,b in zip(drains,drains[1:])), 'state/drain trace mismatch')
    require(all(len(v)==len(STATE_FIELDS) and all(type(x) is int and 0<=x<=255 for x in v)
                for _,_,_,v in states),'invalid RAM state')
    plays = [b for _,b,c in dispatch if c=='Key { id: 12, down: true }']
    require(len(plays)==1,'PLAY dispatch missing/duplicated')
    before = [x for x in states if x[0]<plays[0]]
    active = [x for x in states if x[0]>=plays[0] and x[3][5]==1]
    require(before and active,'missing pre/post PLAY state')
    def row(x):
        return dict(cycle=x[0],dma_address=x[1],words=x[2],state=dict(zip(STATE_FIELDS,x[3])))
    expected = [2,105,0,127,48]
    return dict(dispatch=dispatch,pre_play=row(before[-1]),first_playing=row(active[0]),
                numeric_agrees=(before[-1][3][:5]==expected and before[-1][3][5:]==[0,0,1]
                                and active[0][3][:5]==expected and active[0][3][5:]==[1,0,1]),
                interpretation='RAM sampled at DMA drain, not exact application or buffer-fill timestamp')


def dispatch_readback_probe(work, aw, ar, tc, image, keys, h, l):
    addresses = diagnostic_layout(aw,ar,tc)
    src = work/'emulator source'
    require(runner.run(['git','rev-parse','HEAD'],src)==runner.EMU,'wrong diagnostic emulator pin')
    require(not runner.run(['git','status','--porcelain','--untracked-files=no'],src),
            'emulator source not clean')
    periph = src/'crates/fm1-soc/src/periph.rs'
    soc = src/'crates/fm1-soc/src/lib.rs'
    periph.write_bytes(replace_once(periph.read_text(),
        'let (_, a) = self.script.pop_front().unwrap();\n            self.apply(&a);',
        'let (at, a) = self.script.pop_front().unwrap();\n'
        '            eprintln!("vw dispatch {} {} {:?}", at, self.cycles, a);\n'
        '            self.apply(&a);').encode())
    soc.write_bytes(replace_once(soc.read_text(),
        'half.extend((0..words).map(|i| self.read32(adr.wrapping_add(i * 4))));',
        'half.extend((0..words).map(|i| self.read32(adr.wrapping_add(i * 4))));\n'
        '            if let Ok(addrs) = std::env::var("FM1_VW_TRACE_ADDRS") {\n'
        '                let bytes: Vec<u8> = addrs.split(",").map(|a| {\n'
        '                    self.ram_byte(a.parse::<u32>().expect("diagnostic address")).expect("diagnostic RAM")\n'
        '                }).collect();\n'
        '                eprintln!("vw state {} {} {} {:?}", self.periph.cycles, adr, words, bytes);\n'
        '            }').encode())
    runner.run(['git','diff','--check'],src)
    runner.run(['git','diff','--','crates/fm1-soc/src/periph.rs','crates/fm1-soc/src/lib.rs'],
               src,ar/'diagnostic-emulator.patch')
    runner.run(['rustup','run','1.95.0','cargo','build','--release','--locked','-p','fm1-emu','-p','fm1-live'],
               src,ar/'diagnostic-cargo.txt',timeout=1800)
    emu,live=(src/'target/release'/(n+'.exe') for n in ('fm1-emu','fm1-live'))
    env = dict(trace_env(),FM1_VW_TRACE_ADDRS=','.join(map(str,addresses)))
    cwd=aw/'diagnostic';cwd.mkdir()
    hw=ar/'diagnostic-headless.wav'
    runner.run([emu,'--bin',image,'--entry','0x02000120','--ms','4500','--keys',keys,
                '--flash-chip','p25q80','--wav',hw,'--quiet'],cwd,ar/'diagnostic-headless.log',
               env,runner.capture_timeout(4500))
    raw=cwd/'live.raw'
    metrics=ar/'diagnostic-live.json'
    runner.run([*runner.live_args(live,image),'--bench','4500'],cwd,ar/'diagnostic-live.log',
               dict(env,FM1_BENCH_KEYS=live_keys(keys),FM1_BENCH_WAV=str(raw),
                    FM1_BENCH_JSON=str(metrics),FM1_BENCH_FRAMES='panel frames,1000',
                    FM1_BENCH_PANEL='final.ppm'),300)
    lp=raw.read_bytes()
    runner.check_bench(json.loads(metrics.read_text()),lp)
    require(json.loads(metrics.read_text())['starvedHalves']==0,'diagnostic starvation')
    with old.wave.open(str(ar/'diagnostic-live.wav'),'wb') as f:
        f.setparams((2,2,44100,0,'NONE','not compressed'));f.writeframes(lp)
    transparent=(old.read_wav(hw)==h and lp==l)
    rows={name:diagnostic_rows((ar/('diagnostic-'+name+'.log')).read_text(errors='replace'))
          for name in ('headless','live')}
    (ar/'diagnostic-readback.json').write_text(json.dumps(dict(
        rows=rows,pcm_transparent=transparent,
        emulator_binaries={p.name:runner.sha(p) for p in (emu,live)},
        scope='diagnostic overlay only; not an unmodified target qualification or a fill timestamp'),indent=2))
    require(transparent,'diagnostic overlay changed raw PCM; do not interpret as original run')
    require(all(x['numeric_agrees'] for x in rows.values()),'diagnostic numeric state mismatch')


def main(results):
    require(os.name=='nt','Windows target witness required')
    results=results.resolve()
    results.mkdir()
    (results/'pins.json').write_text(json.dumps(dict(
        platform=runner.run(['git','rev-parse','HEAD'],runner.ROOT),cores=PINS,
        emulator=runner.EMU,dinghy=runner.DINGHY,compiler_archive_sha256=runner.TC,
        native_fixture_blob=FIXTURE_BLOB,cases=CASES,
        encoder_ms_per_detent=ENCODER_MS_PER_DETENT,settle_ms=ENCODER_SETTLE_MS,play_ms=PLAY_MS,
        numeric_target_readback='NOT RUN; PCM does not uniquely identify integer controls',
        scope='Windows virtual only; independent/physical acceptance pending'),indent=2))
    old.live_keys=live_keys
    rows={}
    with tempfile.TemporaryDirectory(prefix='VIBEWARE Alien target ') as d:
        work=Path(d).resolve()
        dinghy,tc,emu,live=runner.prepare(work,results)
        for arm,pin in PINS.items():
            aw,ar=work/arm,results/arm
            aw.mkdir();ar.mkdir()
            runner.CORES['xenoresonator']=('xenoresonator_core',pin,'xeno','xeno')
            image,identity=runner.build_target('xenoresonator',aw,dinghy,tc,ar)
            exe=native_exe(aw,ar)
            rows[arm]=dict(identity=identity,cases={})
            for label in ('low','matched','moderate','moderate-high'):
                # Fail first on the previously failing original low journey.
                index=list(CASES).index(label)
                args=CASES[label]
                native=subprocess.check_output([str(exe),'1',str(index)],cwd=aw,timeout=60)
                repeat=subprocess.check_output([str(exe),'257',str(index)],cwd=aw,timeout=60)
                require(native==repeat,'native block partition mismatch')
                ref=native_samples(native)
                (ar/(label+'-native.raw')).write_bytes(native)
                keys=scripts(*args)
                check_settlement(keys)
                narrow = arm=='original' and label=='low'
                if narrow:
                    clean = runner.clean_env
                    try:
                        runner.clean_env = lambda: dict(clean(),FM1_AUDIO_TRACE='1',FM1_BENCH_TRACE='1')
                        receipt=old.capture(aw,ar,emu,live,image,label,keys)
                    finally:
                        runner.clean_env = clean
                else:
                    receipt=old.capture(aw,ar,emu,live,image,label,keys)
                h=old.read_wav(ar/(label+'-0.wav'))
                l=old.read_wav(ar/(label+'-live.wav'))
                fits=dict(headless=waveform(ref,mono(h)),live=waveform(ref,mono(l)))
                row=dict(capture=receipt,live_script=live_keys(keys),
                         native_sha256=hashlib.sha256(native).hexdigest(),oracle=fits,
                         signal=signal(h),live_exact=(h==l))
                (ar/(label+'-analysis.json')).write_text(json.dumps(row,indent=2))
                rows[arm]['cases'][label]=row
                if narrow:
                    phase_repeat(aw,ar,live,image,keys,h,l,ref)
                require(h==l,'headless/live PCM mismatch')
                require(all(x['agrees'] for x in fits.values()),'applied-state PCM oracle mismatch')
    require(len({row['identity']['xip_sha256'] for row in rows.values()})==len(PINS),
            'target executable aliases')
    paired={}
    for label in CASES:
        a,b,c=[rows[arm]['cases'][label] for arm in PINS]
        metrics=[x['signal'] for x in (a,b,c)]
        improved=all(metrics[2][k]>metrics[0][k] and metrics[2][k]>metrics[1][k]
                     for k in ('support','span_frames','energy'))
        paired[label]=dict(original=metrics[0],div8=metrics[1],div32=metrics[2],
                           scoped_positive=improved,disposition='positive' if improved else 'adverse or mixed',
                           steady_realtime=[x['capture']['metrics']['steadyRealtime'] for x in (a,b,c)])
    (results/'paired.json').write_text(json.dumps(dict(rows=rows,paired=paired,
        scope='technical virtual witness; exact numeric readback NOT RUN; adverse moderate cases retained; QA and owner disposition pending'),indent=2))
    print(json.dumps(paired,indent=2))
    for label in ('matched','low'):
        old.compare(rows['original']['cases'][label]['capture']['headless'],
                    rows['div32']['cases'][label]['capture']['headless'])
        require(paired[label]['scoped_positive'],'intended low-damping improvement absent: '+label)


class Tests(unittest.TestCase):
    def test_encoder(self):
        self.assertEqual(live_keys('600-700:N20,2450:K1:+6,2450:K3:+27,2600-2700:PLAY'),
                         '600:N20,700:N20^,2450:e2:+6,2450:e4:+27,2600:PLAY,2700:PLAY^')
        self.assertEqual(live_keys('2450:K3:-27'),'2450:e4:-27')
        for bad in ('1-2:K1','2:K2:+1','2:K3:+0','2-1:PLAY','2:K3:+128','3:K1:+6,2:K3:+27'):
            with self.assertRaises(ValueError):
                live_keys(bad)
    def test_cases(self):
        for label,args in CASES.items():
            s=scripts(*args)
            self.assertIn('3700-3800:HOME',s)
            self.assertIn('2800:PLAY',live_keys(s))
            check_settlement(s)
            self.assertEqual('2450:K1:' in s,args[1]!=0)
            self.assertEqual('2450:K3:' in s,args[2]!=100)
    def test_settlement(self):
        for keys in (scripts(0,0,127).replace('2800-2900','2600-2700'),
                     scripts(20,6,127).replace('2800-2900','2777-2877'),
                     '2800-2900:PLAY,2850:K3:+1',
                     '2450:K3:+27', '2450:K3:+27,2800-2900:PLAY,3000-3100:PLAY'):
            with self.assertRaises(ValueError):
                check_settlement(keys)
        check_settlement('2450:K1:+6,2450:K3:+27,2778-2878:PLAY')
    def test_phase(self):
        x=bytes(256*4)+struct.pack('<hh',2,2)+bytes(255*4)
        t='half 10 ms 1000\nhalf 16 ms 1600\n'
        a=phase_row(x,t)
        self.assertEqual((a['first'],a['first_active_half']),(256,(16,1600)))
        self.assertIsNone(phase_row(x,t+'half 22 ms 2200\n')['first_active_half'])
        for bad in ('','half 10 ms 1000\nhalf 16 ms 999\n'):
            with self.assertRaises(ValueError):
                phase_row(x,bad)
        with self.assertRaises(ValueError):
            phase_row(bytes(len(x)),t)

    def test_oracle(self):
        ref=[0]*100+[int(3000*math.sin(i*0.17)*math.exp(-i/6000)) for i in range(40000)]
        obs=[0]*500+[round(0.38538*x) for x in ref[100:]]
        self.assertTrue(waveform(ref,obs)['agrees'])
        obs[2000]+=1000
        self.assertFalse(waveform(ref,obs)['agrees'])


if __name__=='__main__':
    if sys.argv[1:]==['--test']:
        unittest.main(argv=[sys.argv[0]])
    elif len(sys.argv)==2:
        main(Path(sys.argv[1]))
    else:
        raise SystemExit('usage: xeno_alien_target.py RESULTS | --test')
