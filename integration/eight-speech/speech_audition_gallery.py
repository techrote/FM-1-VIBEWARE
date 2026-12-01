"""Generate private audition specimens from the compiled speech_audition tool."""
import argparse
import csv
import hashlib
import math
from pathlib import Path
import struct
import subprocess
import wave

PHRASE = 'the voice changes shape'
BASE = [57, 100, 128, 128, 35, 180, 50]
AXES = [('pitch',36,84),('rate',50,200),('formant',0,255),('identity',0,255),('breath',0,255),('effort',0,255),('roughness',0,255)]
STYLES = ['spoken','sung','rhythmic','whisper','abstract']

def specimens():
    yield 'chimera-baseline', ['text', PHRASE, *BASE]
    for i,(axis,low,high) in enumerate(AXES):
        for label,value in [('low',low),('high',high)]:
            c=BASE.copy(); c[i]=value
            yield f'chimera-{axis}-{label}', ['text', PHRASE, *c]
    yield 'chimera-phoneme', ['phonemes','M AE1 SH IY2 N SIL V OW1 K AH L', *BASE]
    for i,style in enumerate(STYLES):
        yield f'herald-{style}', ['herald',i]

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('executable',type=Path); ap.add_argument('output',type=Path)
    a=ap.parse_args(); exe=a.executable.resolve(); a.output.mkdir()
    rows=[]; logs=[]
    for name,args in specimens():
        p=a.output/(name+'.wav')
        result=subprocess.run([str(exe),args[0],str(p),*map(str,args[1:])],check=True,capture_output=True,text=True,timeout=60)
        logs.append(name+'\n'+result.stdout)
        with wave.open(str(p),'rb') as w:
            assert (w.getnchannels(),w.getsampwidth(),w.getframerate())==(1,2,24000)
            n=w.getnframes(); raw=w.readframes(n)
        assert len(raw)==n*2 and n>12000 and raw[-24000:]==b'\0'*24000
        samples=struct.unpack('<%dh'%n,raw); peak=max(map(abs,samples)); active=samples[:-12000]
        assert peak<=16000 and (peak==0)==(name=='chimera-effort-low')
        rms=math.sqrt(sum(x*x for x in active)/len(active))
        rows.append([name,n,peak,f'{rms:.3f}',sum(x!=0 for x in active),hashlib.sha256(raw).hexdigest(),hashlib.sha256(p.read_bytes()).hexdigest()])
    with (a.output/'measurements.csv').open('w',newline='',encoding='utf-8') as f:
        w=csv.writer(f,lineterminator='\n');w.writerow(['name','frames_including_panic_tail','peak','rms_excluding_panic_tail','nonzero_frames','pcm_sha256','wav_sha256']);w.writerows(rows)
    (a.output/'events.txt').write_text('\n'.join(logs),encoding='utf-8',newline='\n')
    by={r[0]:r for r in rows}; b=by['chimera-baseline']
    for axis,_,_ in AXES:
        lo,hi=by[f'chimera-{axis}-low'],by[f'chimera-{axis}-high']
        assert len({b[5],lo[5],hi[5]})==3
        if axis=='rate':assert lo[1]>b[1]>hi[1]
        else:assert lo[1]==b[1]==hi[1]
    assert len({by['herald-'+s][5] for s in STYLES})==len(STYLES)
    print(f'{len(rows)} specimens: matched controls, styles, bounds and panic tails PASS')

if __name__=='__main__':main()
