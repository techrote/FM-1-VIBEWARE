"""Private host evaluator: build embedded WASM and matched native gesture study."""
import base64, ctypes as C, json, math, pathlib as P, subprocess as S, sys, tempfile, wave
r=P.Path(__file__).resolve().parent
out=P.Path(sys.argv[1]).resolve(); cc=sys.argv[2] if len(sys.argv)>2 else 'gcc'
out.mkdir(parents=True,exist_ok=True); (out/'gallery').mkdir(exist_ok=True)
def put(path,data):
    if path.exists(): assert path.read_bytes()==data,path
    else: path.write_bytes(data)
with tempfile.TemporaryDirectory() as d:
    d=P.Path(d); (d/'string.h').write_text('#include <stddef.h>\nvoid *memset(void *,int,size_t);\n')
    wasm=d/'poly.wasm'; exports=['panel_init','panel_command','panel_render','panel_state']
    S.run(['clang','--target=wasm32','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-ffreestanding','-fno-builtin','-nostdlib','-I'+str(d),'xeno.c','poly_panel.c','-Wl,--no-entry','-Wl,--export-memory',*['-Wl,--export='+s for s in exports],'-o',str(wasm)],cwd=r,check=True)
    html=(r/'studio_live.html').read_text().replace('__WASM__',base64.b64encode(wasm.read_bytes()).decode()).replace('__WORKLET__',(r/'poly_worklet.js').read_text()).replace('__QUEUE__',(r/'studio_gestures.js').read_text())
    put(out/'Live Lattice.html',html.encode()); print('WASM bytes',wasm.stat().st_size)
    so=d/'panel.so'; S.run([cc,'-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-fPIC','-shared','-fsanitize=undefined','-fno-sanitize-recover=all',*(['-fsanitize-trap=undefined'] if 'clang' in cc else []),'xeno.c','poly_panel.c','-o',str(so)],cwd=r,check=True)
    lib=C.CDLL(str(so));lib.panel_init.argtypes=[C.c_uint32,C.c_int];lib.panel_command.argtypes=[C.c_int]*5;lib.panel_render.argtypes=[C.c_uint];lib.panel_render.restype=C.POINTER(C.c_int16)
    fixtures={}
    for mode,name in [(0,'01-fixed'),(1,'02-live-sweep')]:
        e=[]
        def ev(t,op,s=-1,a=0,b=0,c=0):e.append([t,op,s,a,b,c])
        for s,(m,i,a,b) in enumerate([(2,7,100,75),(0,-5,75,60),(1,12,92,100),(3,0,55,30)]):
            ev(0,4,s,m);ev(0,5,s,i);ev(0,6,s,a,b);ev(0,8,s,96,0,72)
        ev(0,7,-1,64,1)
        for base,chord in [(200,[43,50,58,65]),(4200,[46,53,60,69]),(8200,[48,55,63,74])]:
            ev(base,2,-1,1)
            for i,n in enumerate(chord):ev(base+i*140,0,-1,n,105-i*5);ev(base+i*140+120,1,-1,n)
            if mode:
                for t in range(base+800,base+3200,34):
                    k=(t-base-800)/2400; x=round(64+59*math.sin(2*math.pi*k)); y=round(64+59*math.cos(2*math.pi*k));ev(t,6,-1,x,y);ev(t,7,-1,round(64+59*math.sin(4*math.pi*k)),1)
            # Restore identical preparation at phrase boundaries.
            for s,(a,b) in enumerate([(100,75),(75,60),(92,100),(55,30)]):ev(base+3300,6,s,a,b)
            ev(base+3300,7,-1,64,1);ev(base+3400,2,-1,0)
        ev(12000,3);ev(12300,3); e.sort(key=lambda x:x[0]);fixtures[name]=e
        assert lib.panel_init(42,4);data=bytearray();pos=0
        for t,*args in e:
            left=t*24-pos
            while left:
                k=min(left,251);p=lib.panel_render(k);assert p;data.extend(C.string_at(p,k*2));left-=k;pos+=k
            assert lib.panel_command(*args),args
        assert data[-14400:]==bytes(14400)
        f=d/'render.wav'
        with wave.open(str(f),'wb') as w:w.setparams((1,2,24000,0,'NONE','not compressed'));w.writeframes(data)
        put(out/'gallery'/f'{name}.wav',f.read_bytes()); print(cc,name,pos,'frames',len(e),'events')
    put(out/'fixtures.json',(json.dumps(fixtures,indent=2)+'\n').encode())
