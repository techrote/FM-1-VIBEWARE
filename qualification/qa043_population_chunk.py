"""QA-043: sequential actual Chimeravox adapter; no USB/ISR/physical claim.
Run with Python 3 on a clean exact PLATFORM source tree and gcc/clang.
"""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile

PINS = {
    'instruments/tts_population/fm1_app.h': 'd221b3d71a1ab9dc4b3fcdcda58097af1c58694e',
    'instruments/tts_population/population.c': '648d23fd5ecfc6a2441a9db54129ced05bd4df55',
    'instruments/tts_population/population.h': '233dffb5bb70c203133a389ddfb23a9c358801df',
    'instruments/voxform/voxform.c': '5733f00a82d889d63d409c43763485bfacb32fd1',
    'instruments/voxform/voxform.h': 'f63cbd1df532a452e71e741f7ce8b20ba75a1d69',
    'platform/companion/population_endpoint.h': '3e21dfeae5ecf3c2d980f14fa8155796c0c94100',
    'platform/companion/population_receipt.h': 'ea5382b7dd956d349dd010c565b23fe2a50ae451',
    'platform/companion/population_origin.h': '0a41fc6a41868226aa1b37a3fefb978dbe6b755c',
    'platform/emulator/rate.h': '5f568b0e76df2f1082c5b6c037617674c95c5629',
}
DRIVER = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "population_endpoint.h"
#include "population_receipt.h"
#include "population_origin.h"
#include "rate.h"
#define RING_PUBLISH() ((void)0)
static uint32_t fm1_ticks(void){return 0;}
#include "adapter.inc"
static unsigned block(unsigned n,int emit){
    int32_t out[512]={0};assert(n<=256);app_audio(out,n);unsigned nz=0;
    for(unsigned i=0;i<n;i++){assert(out[2*i]==out[2*i+1]);nz+=out[2*i]!=0;}
    if(emit)assert(fwrite(out,sizeof *out,2*n,stdout)==2*n);
    return nz;
}
static void partition(uint32_t token,unsigned mode,const char *phrase,unsigned mask){
    char scratch[7];unsigned start=0;uint32_t version=wanted.version,w=wr;
    for(unsigned i=1;i<=7;i++)if(i==7||(mask&(1u<<(i-1)))){
        unsigned len=i-start;memcpy(scratch,phrase+start,len);
        assert(population_companion_text_chunk(token,mode,start,scratch,len));
        memset(scratch,'X',len);start=i;
    }
    assert(wanted.version==version&&wr==w&&staged_length==7);
    assert(!memcmp(staged_text,phrase,7));
}
static void faults(uint32_t token,uint32_t stale,unsigned mode,const char *phrase){
    uint32_t v=wanted.version,w=wr,s=slot,o=overflow;
    char bad[7];memcpy(bad,phrase,7);
    for(unsigned i=0;i<7;i++){
        bad[i]=0;assert(!population_companion_text_chunk(token,mode,0,bad,7));bad[i]=phrase[i];
    }
    assert(!population_companion_text_chunk(stale,mode,0,phrase,7));
    assert(!population_companion_text_chunk(token,mode,8,phrase,1));
    assert(!population_companion_text_chunk(token,mode^1u,7,phrase,1));
    assert(!population_companion_text_chunk(token,mode,SIZE_MAX,phrase,1));
    assert(population_companion_text_commit_current(stale,mode,7)==POP_REFUSED);
    assert(population_companion_text_commit_current(token,mode^1u,7)==POP_REFUSED);
    assert(population_companion_text_commit_current(token,mode,6)==POP_REFUSED);
    assert(!population_companion_panic(stale));
    assert(wanted.version==v&&wr==w&&slot==s&&overflow==o);
    assert(staged_length==7&&staged_mode==mode&&!memcmp(staged_text,phrase,7));
}
int main(int argc,char **argv){
    assert(argc==6);unsigned mode=strtoul(argv[1],0,10),mask=strtoul(argv[2],0,10);
    unsigned pitch=strtoul(argv[3],0,10),busy=strtoul(argv[4],0,10),explicit_note=strtoul(argv[5],0,10);
    const char *phrase=mode?"AA1 IY2":"one two";
    uint32_t stale=population_companion_begin();assert(stale);
    assert(population_companion_text_chunk(stale,mode,0,phrase,7));
    assert(population_companion_end(stale));
    uint32_t token=population_companion_begin();assert(token&&token!=stale);
    assert(population_companion_text_commit_current(token,mode,7)==POP_REFUSED);
    assert(population_companion_text_chunk(token,mode,0,phrase,7));
    assert(population_companion_panic(token));
    assert(population_companion_text_commit_current(token,mode,7)==POP_REFUSED);
    assert(!population_companion_text_chunk(token,mode,7,phrase,1));
    PopAppliedReceipt receipt;assert(!population_companion_read_audio(token,&receipt));
    assert(block(256,0)==0);assert(population_companion_read_audio(token,&receipt));
    assert(!receipt.event_valid&&receipt.muted);
    if(busy){
        for(unsigned i=0;i<CAP;i++)trigger(48+i);
        assert(wr-rd==CAP);assert(population_companion_parameter(token,POP_PITCH,36));
    }
    if(mask!=64){partition(token,mode,phrase,mask);faults(token,stale,mode,phrase);}
    if(busy){
        assert(mask!=64);uint32_t w=wr,v=wanted.version,o=overflow;
        assert(population_companion_text_commit_current(token,mode,7)==POP_BUSY);
        assert(wr==w&&wanted.version==v&&overflow==o+1&&staged_length==7);
        assert(block(256,1)>0);
    }
    assert(population_companion_parameter(token,POP_PITCH,pitch));
    uint32_t id=event_id;
    if(mask==64)assert(population_companion_submit_text(token,mode,phrase,7,pitch)==POP_QUEUED);
    else if(explicit_note)assert(population_companion_text_commit(token,mode,7,pitch)==POP_QUEUED);
    else assert(population_companion_text_commit_current(token,mode,7)==POP_QUEUED);
    assert(event_id==id+1&&staged_length==0);
    assert(population_companion_text_commit_current(token,mode,7)==POP_REFUSED);
    assert(population_companion_read_audio(token,&receipt));assert(receipt.event_id!=id+1);
    if(busy)for(unsigned i=0;i<CAP-1;i++)block(256,1);
    unsigned nz=block(256,1);assert(population_companion_read_audio(token,&receipt));
    assert(receipt.event_valid&&receipt.event_id==id+1&&receipt.owner==pitch);
    assert(receipt.controls.pitch==pitch&&receipt.event_origin==token&&receipt.active_origin==token&&!receipt.pending);
    for(unsigned i=0;i<15;i++)nz+=block(256,1);
    assert(nz>0);assert(population_companion_end(token));
    assert(!population_companion_read_audio(token,&receipt));
    for(unsigned i=0;i<86;i++)assert(block(256,0)==0);
    assert(block(34,0)==0); /* 22050 frames of retirement silence */
    return 0;
}
'''

def main():
    p = argparse.ArgumentParser(); p.add_argument('root', type=Path); args = p.parse_args()
    root = args.root.resolve()
    for name, pin in PINS.items():
        data = (root / name).read_bytes()
        assert hashlib.sha1(b'blob %d\0' % len(data) + data).hexdigest() == pin, name
    data = (root / next(iter(PINS))).read_bytes()
    fragment = data[data.index(b'enum { CAP=4 };'):data.index(b'static unsigned adjust')]
    all_digests = []
    with tempfile.TemporaryDirectory(prefix='qa 043 ') as t:
        d = Path(t); (d / 'adapter.inc').write_bytes(fragment); (d / 'driver.c').write_text(DRIVER)
        for cc in ('gcc', 'clang'):
            exe = d / cc
            subprocess.run([cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                            '-Wno-unused-function', '-Wno-unused-variable', '-fsanitize=undefined',
                            '-fno-sanitize-recover=all', '-I'+str(root/'platform/companion'),
                            '-I'+str(root/'platform/emulator'), str(d/'driver.c'),
                            str(root/'instruments/voxform/voxform.c'),
                            str(root/'instruments/tts_population/population.c'), '-o', str(exe)], check=True)
            def run(*values):
                return subprocess.check_output([str(exe), *map(str, values)], cwd=d, timeout=10)
            hashes=[]
            for mode in range(2):
                ref=run(mode,64,72,0,0)
                for mask in range(64):
                    assert run(mode,mask,72,0,0)==ref, (cc,mode,mask)
                hashes.append(hashlib.sha256(ref).hexdigest())
                for pitch in range(36,85):
                    explicit=run(mode,42,pitch,1,1)
                    assert run(mode,42,pitch,1,0)==explicit,(cc,mode,pitch)
                    hashes.append(hashlib.sha256(explicit).hexdigest())
            all_digests.append(hashes)
            print(cc, '128 partition comparisons; 98 busy retry comparisons; 326 executions')
    assert all_digests[0]==all_digests[1]
    print('cross-compiler PCM digest', hashlib.sha256(''.join(all_digests[0]).encode()).hexdigest())

if __name__ == '__main__':
    main()
