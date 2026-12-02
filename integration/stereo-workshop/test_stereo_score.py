"""Author integration witness; not independent donor qualification."""
import ctypes as C, hashlib, json, pathlib as P, subprocess as S, sys, tempfile, wave, struct
R=P.Path(__file__).resolve().parent
SRC=R/'src' if (R/'src').is_dir() else R.parents[1]/'instruments'/'xenoresonator'
RUNNER=SRC/'stereo_score.c' if (SRC/'stereo_score.c').is_file() else R/'stereo_score.c'
def sha(b): return hashlib.sha256(b).hexdigest()
def score(events):
    return '# duration_ms seed voices\n12300 42 4\n# ms op slot a b c\n'+''.join(' '.join(map(str,e))+'\n' for e in events)
def events(mode):
    e=[]
    def ev(t,op,s=-1,a=0,b=0,c=0): e.append([t,op,s,a,b,c])
    for s,(m,i,a,b) in enumerate([(2,7,100,75),(0,-5,75,60),(1,12,92,100),(3,0,55,30)]):
        ev(0,4,s,m);ev(0,5,s,i);ev(0,6,s,a,b);ev(0,8,s,96,0,72)
    ev(0,7,-1,64,1)
    for base,chord in [(200,[43,50,58,65]),(4200,[46,53,60,69]),(8200,[48,55,63,74])]:
        ev(base,2,-1,1)
        for i,n in enumerate(chord): ev(base+i*140,0,-1,n,105-i*5);ev(base+i*140+120,1,-1,n)
        if mode:
            for t in range(base+800,base+3200,34):
                u=(t-base-800)*512//2400;ev(t,10,-1,min(u,512-u))
        ev(base+3300,10,-1,0);ev(base+3400,2,-1,0)
    ev(12000,3);ev(12300,3);e.sort(key=lambda x:x[0]);return e

def pcm(p):
    with wave.open(str(p),'rb') as w:
        assert (w.getnchannels(),w.getsampwidth(),w.getframerate(),w.getnframes())==(2,2,24000,295200)
        return w.readframes(w.getnframes())

def direct(lib, e):
    assert lib.panel_init(42,4)
    pos=0; out=bytearray()
    for t,*args in e:
        left=t*24-pos
        while left:
            n=min(left,251);p=lib.panel_stereo(n);assert p
            out.extend(C.string_at(p,n*4));left-=n;pos+=n
        assert lib.panel_command(*args)
    return bytes(out)

def main():
    output=P.Path(sys.argv[1]).resolve();output.mkdir(parents=True,exist_ok=False)
    cc=sys.argv[2] if len(sys.argv)>2 else 'gcc'
    with tempfile.TemporaryDirectory(prefix='vibeware stereo build ') as d:
        d=P.Path(d); exe=d/'stereo-score'; so=d/'stereo.so'
        flags=[cc,'-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=undefined','-fno-sanitize-recover=all']
        if 'clang' in cc: flags+=['-fsanitize-trap=undefined']
        files=[str(SRC/'xeno.c'),str(SRC/'stereo_panel.c')]
        S.run(flags+files+[str(RUNNER),'-o',str(exe)],check=True)
        S.run(flags+['-shared','-fPIC']+files+['-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.panel_init.argtypes=[C.c_uint32,C.c_int];lib.panel_command.argtypes=[C.c_int]*5
        lib.panel_stereo.argtypes=[C.c_uint];lib.panel_stereo.restype=C.POINTER(C.c_int16)
        def run(inp,out,block=256,good=True):
            r=S.run([str(exe),str(inp),str(out),str(block)],capture_output=True)
            assert (r.returncode==0)==good,(r.returncode,r.stderr)
        receipts={}; rendered={}
        for mode,name in [(0,'center'),(1,'width')]:
            e=events(mode); inp=output/(name+'.txt');inp.write_text(score(e),encoding='ascii')
            target=output/(name+'.wav');run(inp,target)
            p=pcm(target); assert p==direct(lib,e);assert p[-28800:]==bytes(28800)
            for block in (1,37):
                alt=d/f'{name}-{block}.wav';run(inp,alt,block);assert alt.read_bytes()==target.read_bytes()
            rendered[name]=p
            side=sum((l-r)**2 for l,r in struct.iter_unpack('<hh',p))/295200
            receipts[name]={'wav_sha256':sha(target.read_bytes()),'pcm_sha256':sha(p),'frames':295200,'side_rms':side**.5,'panic_frames':7200}
        a=rendered['center'];b=rendered['width'];assert a!=b
        assert all(l+r==x+y for (l,r),(x,y) in zip(struct.iter_unpack('<hh',a),struct.iter_unpack('<hh',b)))
        receipts['changed_stereo_frames']=sum(x!=y for x,y in zip(struct.iter_unpack('<hh',a),struct.iter_unpack('<hh',b)))
        e=events(1)
        # New user composition: transpose note-on/off events, and change one pan trajectory.
        for event in e:
            if event[1] in (0,1):event[3]+=3
            if event[1]==10:event[3]//=2
        inp=output/'edited.txt';inp.write_text(score(e),encoding='ascii'); target=output/'edited.wav';run(inp,target,37)
        p=pcm(target);assert p==direct(lib,e) and p!=b and p[-28800:]==bytes(28800)
        receipts['edited']={'wav_sha256':sha(target.read_bytes()),'frames':295200}
        good=output/'width.wav';before=good.read_bytes();run(output/'width.txt',good,good=False);assert good.read_bytes()==before
        negatives=[b'1000 42 4\n0 10 -1 257 0 0\n',b'1000 42 4\n5 3 -1 0 0 0\n4 3 -1 0 0 0\n',b'120001 42 4\n',b'1000 42 4\n0 3 -1 0 0 0 junk\n',b'1000 42 4\n0 3 -1 0 0 0\0\n',b'1000 42 4\n0 3 -1 0 0 0\n'+b' '*300,b'1000 42 5\n',b'1000 42 4\n1001 3 -1 0 0 0\n',b'1000 42 4\n0 10 -1 99999999999999 0 0\n']
        for i,bad in enumerate(negatives):
            inp=d/f'bad-{i}.txt';inp.write_bytes(bad);target=d/f'bad-{i}.wav';run(inp,target,good=False);assert not target.exists()
        receipts['negative_cases']=len(negatives)+1
        receipts['block_partitions']=[1,37,256];receipts['direct_panel_partition']=251
        receipts['donor']='ce42348b28fabee5e4545e064533d336f45fe3b2';receipts['compiler']=S.check_output([cc,'--version'],text=True).splitlines()[0]
        (output/'receipt.json').write_text(json.dumps(receipts,indent=2)+'\n')
        print(json.dumps(receipts,indent=2))
if __name__=='__main__':main()
