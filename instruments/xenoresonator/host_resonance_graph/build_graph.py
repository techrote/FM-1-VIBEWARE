"""Generate a temporary experimental score front end from the exact admitted parser.
No mutation of the pinned input. Each textual replacement must match once."""
import hashlib, pathlib, sys
p=pathlib.Path(sys.argv[1]); out=pathlib.Path(sys.argv[2]); raw=p.read_bytes()
if hashlib.sha1(b'blob '+str(len(raw)).encode()+b'\0'+raw).hexdigest()!='30f15929f9225360b418757d175ed0d399b60e79': raise ValueError('unrecognized score source')
s=raw.decode('utf-8')
def edit(a,b):
    global s
    if s.count(a)!=1: raise ValueError('source mismatch: '+a)
    s=s.replace(a,b)
edit('#include "resonant_bridge.h"','#include "graph.h"')
edit('XenoBridge core;','XenoGraph graph;')
edit('XenoBridge *k=&p->core;','XenoBridge *k=&p->graph.bridge;')
edit('xb_set(k,1,(unsigned)a*p->scale/100u)','xg_uniform(&p->graph,(unsigned)a*p->scale/100u)')
edit('    case 10:', '    case 11:return !c&&range(b,0,127)&&xg_pair(&p->graph,s,a,(int)((unsigned)b*p->scale/100u));\n    case 10:')
edit('xb_reset(&p->core,s->seed,s->material,s->count)','xg_reset(&p->graph,s->seed,s->material,s->count)')
edit('xb_set(&p->core,1,0)','xg_uniform(&p->graph,0)')
edit('!range(v[1],0,10)','!range(v[1],0,11)')
edit('xb_panic(&p.core)','xb_panic(&p.graph.bridge)')
edit('xb_render(&p.core,&mono,1)','xg_render(&p.graph,&mono,1)')
edit('p.core.last[j]','p.graph.bridge.last[j]')
out.write_text(s,encoding='utf-8',newline='\n')
