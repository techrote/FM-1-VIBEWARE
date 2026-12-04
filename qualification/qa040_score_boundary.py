import concurrent.futures as cf
import hashlib,json,subprocess,sys,tempfile,wave
from pathlib import Path

# Independently measure cue length, then construct the nearest reachable
# score below the 120-second limit and one millisecond beyond it.
def run(score_script,exe):
    score_script,exe=Path(score_script).resolve(),Path(exe).resolve()
    with tempfile.TemporaryDirectory(prefix='QA score boundary ') as tmp:
        d=Path(tmp)
        controls=[57,100,128,128,35,180,50]
        cue=dict(mode='phonemes',payload='AA1',controls=controls,gap_ms=0)
        clip=d/'direct.wav'
        subprocess.run([str(exe),'phonemes',str(clip),'AA1',*map(str,controls)],check=True,stdout=subprocess.DEVNULL)
        with wave.open(str(clip),'rb') as w:
            assert w.getparams()[:3]==(1,2,24000)
            pcm=w.readframes(w.getnframes())
        assert any(pcm[:-24000]) and not any(pcm[-24000:])
        voice=pcm[:-24000]; frames=len(voice)//2
        gap_ms=(2880000-12000-32*frames)//24
        assert 0<=gap_ms<=32*5000
        gaps=[min(5000,max(0,gap_ms-i*5000)) for i in range(32)]
        assert sum(gaps)==gap_ms and gaps[-1]<5000
        score=[dict(cue,gap_ms=g) for g in gaps]
        raw=json.dumps(score).encode(); path=d/'score.json'
        path.write_bytes(raw+b' '*(32768-len(raw)))
        def call(p,out):
            return subprocess.run([sys.executable,str(score_script),str(exe),str(p),str(out)],cwd=d.parent,capture_output=True,text=True,timeout=120)
        out=d/'limit.wav'; result=call(path,out); assert result.returncode==0,result.stderr
        expected=b''.join(voice+b'\0'*(48*g) for g in gaps)+b'\0'*24000
        with wave.open(str(out),'rb') as w:
            assert w.getnframes()==len(expected)//2 and w.readframes(w.getnframes())==expected
        assert 0<=2880000-len(expected)//2<24
        receipt=json.loads(result.stdout)
        assert receipt['pcm_sha256']==hashlib.sha256(expected).hexdigest()
        for i,row in enumerate(receipt['cues']):
            assert (row['start'],row['frames'],row['gap_frames'])==(i*frames+24*sum(gaps[:i]),frames,gaps[i]*24)
        for name,bad in [('byte-over',path.read_bytes()+b' '),('duration-over',json.dumps(score[:-1]+[dict(score[-1],gap_ms=gaps[-1]+1)]).encode()),('cue-over',json.dumps(score+[cue]).encode())]:
            p=d/(name+'.json'); p.write_bytes(bad); dest=d/(name+'.wav')
            result=call(p,dest); assert result.returncode==2 and not dest.exists(),(name,result.stderr)
        # Same output, different actual audio, launched simultaneously.
        inputs=[]; references=[]
        for i in range(4):
            p=d/f'race {i}.json'; p.write_text(json.dumps([dict(cue,controls=[36+i*12,*controls[1:]])])); inputs.append(p)
            dest=d/f'reference {i}.wav'; assert call(p,dest).returncode==0; references.append(dest.read_bytes())
        assert len(set(references))==4
        shared=d/'shared.wav'
        with cf.ThreadPoolExecutor(max_workers=4) as pool:
            results=list(pool.map(lambda p:call(p,shared),inputs))
        codes=[x.returncode for x in results]; assert sorted(codes)==[0,2,2,2],codes
        assert shared.read_bytes()==references[codes.index(0)]
        print(json.dumps(dict(voice_frames=frames,limit_frames=len(expected)//2,pcm_sha256=receipt['pcm_sha256'],refusals=3,race_codes=codes)))

if __name__=='__main__':
    run(*sys.argv[1:])
