"""Build host-only stereo studio and two matched actual-core PCM fixtures."""
import base64, ctypes as C, json, pathlib as P, subprocess as S, sys, tempfile, wave
r=P.Path(__file__).resolve().parent
out=P.Path(sys.argv[1]).resolve(); cc=sys.argv[2] if len(sys.argv)>2 else 'gcc'
out.mkdir(parents=True,exist_ok=True); (out/'gallery').mkdir(exist_ok=True)
def put(path,data):
    if path.exists(): assert path.read_bytes()==data,path
    else: path.write_bytes(data)
def swap(s,old,new):
    assert s.count(old)==1,old
    return s.replace(old,new)
with tempfile.TemporaryDirectory() as d:
    d=P.Path(d); (d/'string.h').write_text('#include <stddef.h>\nvoid *memset(void *,int,size_t);\n')
    wasm=d/'stereo.wasm'; exports=['panel_init','panel_command','panel_stereo','panel_state','panel_pan']
    S.run(['clang','--target=wasm32','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-ffreestanding','-fno-builtin','-nostdlib','-I'+str(d),'xeno.c','stereo_panel.c','-Wl,--no-entry','-Wl,--export-memory',*['-Wl,--export='+s for s in exports],'-o',str(wasm)],cwd=r,check=True)
    work=(r/'poly_worklet.js').read_text()
    work=swap(work,'const out=outputs[0][0];if(!out)return true;const p=this.e.panel_render(out.length);if(!p){out.fill(0);return false;}const pcm=new Int16Array(this.e.memory.buffer,p,out.length);for(let i=0;i<out.length;i++){out[i]=pcm[i]/32768;this.peak=Math.max(this.peak,Math.abs(pcm[i]));}', 'const out=outputs[0][0],right=outputs[0][1];if(!out)return true;const p=right&&right.length===out.length&&this.e.panel_stereo(out.length);if(!p){out.fill(0);if(right)right.fill(0);return false;}const pcm=new Int16Array(this.e.memory.buffer,p,out.length*2);for(let i=0;i<out.length;i++){out[i]=pcm[2*i]/32768;right[i]=pcm[2*i+1]/32768;this.peak=Math.max(this.peak,Math.abs(pcm[2*i]),Math.abs(pcm[2*i+1]));}')
    queue=swap((r/'studio_gestures.js').read_text(),"kind!=='xy'&&kind!=='bridge'","kind!=='xy'&&kind!=='bridge'&&kind!=='width'")
    html=(r/'studio_live.html').read_text().replace('Live Lattice','Stereo Lattice')
    html=swap(html,'outputChannelCount:[1]','outputChannelCount:[2]')
    # Retain the original donor template; use the admitted file-origin worklet loader.
    # Embedded worklet is ASCII; btoa preserves its exact bytes.
    work.encode('ascii')
    html=swap(html,"const url=URL.createObjectURL(new Blob([$ ('worklet').textContent],{type:'text/javascript'}));try{await ac.audioWorklet.addModule(url);}finally{URL.revokeObjectURL(url);}","const source=$('worklet').textContent,local=location.protocol==='file:',url=local?'data:text/javascript;base64,'+btoa(source):URL.createObjectURL(new Blob([source],{type:'text/javascript'}));try{await ac.audioWorklet.addModule(url);}finally{if(!local)URL.revokeObjectURL(url);}")
    html=swap(html,'<label>Monitor gain','<label>Symmetric stereo width (resets layout) <input id="width" type="range" min="0" max="256" value="192"></label><label>Spatial layout <select id="panPattern"><option value="width">Symmetric spread</option><option value="center">Centered</option><option value="cross">Crossed voices</option><option value="left">Left arc</option><option value="right">Right arc</option><option value="custom">Custom</option></select></label><div id="panControls"><label>Slot 1 pan · <output id="panRead0"></output><input id="pan0" type="range" min="0" max="256" step="1" value="32"></label><label>Slot 2 pan · <output id="panRead1"></output><input id="pan1" type="range" min="0" max="256" step="1" value="224"></label><label>Slot 3 pan · <output id="panRead2"></output><input id="pan2" type="range" min="0" max="256" step="1" value="80"></label><label>Slot 4 pan · <output id="panRead3"></output><input id="pan3" type="range" min="0" max="256" step="1" value="176"></label></div><small>Requested pan positions follow allocator slots, not pitches. 0 left, 128 centre, 256 right. Width changes are atomic; custom layouts reconcile one slot at a time.</small><label>Monitor gain')
    html=swap(html,"function bridge(){","// The width command remains atomic. One spatial command may be in flight;\n// reconcile the latest requested vector only after its acknowledgement.\nconst panPatterns={center:[128,128,128,128],cross:[0,256,208,48],left:[0,48,96,144],right:[112,160,208,256]};\nconst spread=w=>[-128,128,-64,64].map(v=>128+Math.trunc(v*w/256));\nlet panWant=spread(192),panAck=[128,128,128,128],panWidth=192,panFlight=null;\nfunction showPan(){for(let i=0;i<4;i++){$('pan'+i).value=String(panWant[i]);$('panRead'+i).textContent=String(panWant[i]);}}\nfunction spatialReset(){panAck=[128,128,128,128];panFlight=null;}\nfunction spatialPump(){\n if(!active||panFlight)return;\n const i=panWant.findIndex((v,k)=>v!==panAck[k]);if(i<0)return;\n const values=panWidth===null?panAck.map((v,k)=>k===i?panWant[i]:v):panWant.slice();\n const args=panWidth===null?[10,i,panWant[i],0,0]:[10,-1,panWidth,0,0];\n const id=send(args,true);if(id!==null)panFlight={id,values};\n}\nfunction spatialAck(id){if(panFlight?.id===id){panAck=panFlight.values;panFlight=null;spatialPump();}}\nfunction layoutPan(values){if(values.length!==4||values.some(v=>!Number.isInteger(v)||v<0||v>256))return false;panWidth=null;panWant=values.slice();showPan();return true;}\nfunction width(){const w=n('width');if(!Number.isInteger(w)||w<0||w>256)return;$('panPattern').value='width';panWidth=w;panWant=spread(w);showPan();}\nfunction choosePanPattern(){const name=$('panPattern').value;if(name==='width')width();else if(Object.hasOwn(panPatterns,name))layoutPan(panPatterns[name]);}\nfunction editPan(i){const value=n('pan'+i);if(!Number.isInteger(value)||value<0||value>256){showPan();return;}panWidth=null;panWant[i]=value;$('panPattern').value='custom';showPan();}\nfunction bridge(){")
    html=swap(html,"cmd(7,-1,n('bridge'),Number($('smooth').checked));}","cmd(7,-1,n('bridge'),Number($('smooth').checked));spatialPump();}")
    html=swap(html,"$('gain').oninput=", "$('width').oninput=width;$('panPattern').onchange=choosePanPattern;for(let i=0;i<4;i++)$('pan'+i).oninput=()=>editPan(i);showPan();$('gain').oninput=")
    html=swap(html,"q.reset();pending.clear();","q.reset();spatialReset();pending.clear();")
    html=swap(html,"q.ack(m.ack);","q.ack(m.ack);spatialAck(m.ack);")
    html=swap(html,"if(active)q.pump(args=>send(args,true));","if(active){q.pump(args=>send(args,true));spatialPump();}")
    html=html.replace('Same score, fixed versus continuously swept contact and bridge. No normalization.','Same score, centered versus live stereo width sweep. No normalization.').replace('gallery/01-fixed.wav','gallery/01-center.wav').replace('gallery/02-live-sweep.wav','gallery/02-width.wav')
    html=html.replace('__WASM__',base64.b64encode(wasm.read_bytes()).decode()).replace('__WORKLET__',work).replace('__QUEUE__',queue)
    put(out/'Stereo Lattice.html',html.encode()); print('WASM bytes',wasm.stat().st_size)
    def lib(name,source,stereo):
        so=d/name; S.run([cc,'-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-fPIC','-shared','-fsanitize=undefined','-fno-sanitize-recover=all',*(['-fsanitize-trap=undefined'] if 'clang' in cc else []),'xeno.c',source,'-o',str(so)],cwd=r,check=True)
        l=C.CDLL(str(so));l.panel_init.argtypes=[C.c_uint32,C.c_int];l.panel_command.argtypes=[C.c_int]*5
        render=l.panel_stereo if stereo else l.panel_render;render.argtypes=[C.c_uint];render.restype=C.POINTER(C.c_int16)
        return l,render
    st,render=lib('stereo.so','stereo_panel.c',True);mo,mono=lib('mono.so','poly_panel.c',False)
    fixtures={}
    for mode,name in [(0,'01-center'),(1,'02-width')]:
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
                    u=(t-base-800)*512//2400;ev(t,10,-1,min(u,512-u))
            ev(base+3300,10,-1,0);ev(base+3400,2,-1,0)
        ev(12000,3);ev(12300,3);e.sort(key=lambda x:x[0]);fixtures[name]=e
        assert st.panel_init(42,4) and mo.panel_init(42,4);data=bytearray();pos=0
        assert not st.panel_command(10,-1,257,0,0) and not st.panel_command(10,4,1,0,0) and not st.panel_command(10,0,0,1,0) and st.panel_pan(0,0)==128
        for t,*args in e:
            left=t*24-pos
            while left:
                k=min(left,251);p=render(k);q=mono(k);assert p and q
                assert all(p[2*j]+p[2*j+1]==q[j] for j in range(k))
                data.extend(C.string_at(p,k*4));left-=k;pos+=k
            assert st.panel_command(*args),args
            if args[0]!=10:assert mo.panel_command(*args),args
        assert data[-28800:]==bytes(28800)
        f=d/'render.wav'
        with wave.open(str(f),'wb') as w:w.setparams((2,2,24000,0,'NONE','not compressed'));w.writeframes(data)
        put(out/'gallery'/f'{name}.wav',f.read_bytes()); print(cc,name,pos,'frames, mono fold exact, panic exact')
    put(out/'fixtures.json',(json.dumps(fixtures,indent=2)+'\n').encode())
