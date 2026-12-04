"""Render deterministic actual-core preset auditions with existing native verifier."""
import json,pathlib,subprocess,sys,wave,hashlib,struct
p=pathlib.Path(__file__).resolve().parent; out=pathlib.Path(sys.argv[2]); out.mkdir(exist_ok=True,parents=True)
for q in json.loads((p/'bank.json').read_text()):
 name=q['name'].lower().replace(' ','-'); rows=[]
 def e(t,op,s,a=0,b=0,c=0):rows.append((t,op,s,a,b,c))
 for i,(m,iv,ex,d,co,ca,cb,pan) in enumerate(q['bodies']):
  e(0,4,i,m);e(0,5,i,iv);e(0,7,i,ex,d,co);e(0,6,i,0,ca);e(0,6,i,1,cb);e(0,10,i,pan)
 for (i,j),v in zip(((0,1),(0,2),(0,3),(1,2),(1,3),(2,3)),q['links']):e(0,12,i,j,v)
 e(0,11,-1,q['gain']);e(20,2,-1,1)
 for k,n in enumerate(q['notes']):e(100+180*k,0,-1,n,q['velocity']-k*5)
 for k,n in enumerate(q['notes']):e(1300+90*k,1,-1,n)
 e(2100,2,-1,0)
 for k,n in enumerate(reversed(q['notes'])):e(2700+150*k,0,-1,n,q['velocity']-k*7)
 for k,n in enumerate(reversed(q['notes'])):e(3900+80*k,1,-1,n)
 rows.sort(key=lambda x:x[0]);score=out/(name+'.txt');score.write_text('12345 0 5000 4\n'+''.join(' '.join(map(str,r))+'\n' for r in rows))
 raw=subprocess.check_output([sys.argv[1],str(score),str(q['gain']),'128']);assert len(raw)==5300*24*4 and not any(raw[-300*24*4:]);v=struct.unpack('<%dh'%(len(raw)//2),raw);assert 0<max(map(abs,v))<32767
 with wave.open(str(out/(name+'.wav')),'wb') as w:w.setparams((2,2,24000,0,'NONE','not compressed'));w.writeframes(raw)
 print(name,max(map(abs,v)),hashlib.sha256(raw).hexdigest())
