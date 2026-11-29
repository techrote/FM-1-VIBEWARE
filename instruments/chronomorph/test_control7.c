#include "control7.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const int lo[]={40,-60,0}, hi[]={220,60,100};
static uint32_t trace=2166136261u;
/* Independent exhaustive nearest-distance oracle, with upward ties. */
static int nearest(int numerator,int denominator,int min,int max) {
    int best=min, distance=INT_MAX;
    for(int x=min;x<=max;x++) {
        int d=abs(x*denominator-numerator);
        if(d<=distance){best=x;distance=d;}
    }
    return best;
}
static int decoded(unsigned k,unsigned n) {
    return nearest(127*lo[k]+(int)n*(hi[k]-lo[k]),127,lo[k],hi[k]);
}
static unsigned encoded(unsigned k,int value) {
    return (unsigned)nearest((value-lo[k])*127,hi[k]-lo[k],0,127);
}
static int value(const cm_state *s,unsigned k) {
    return k==0?s->bpm:k==1?s->warp:s->variation;
}
static void direct(cm_state *s,unsigned k,int v) {
    assert(cm_controls(s,k==0?(unsigned)v:s->bpm,k==1?v:s->warp,k==2?(unsigned)v:s->variation));
}
static void mappings(void) {
    unsigned losses[3]={0};
    for(unsigned k=0;k<3;k++) {
        int prev=lo[k]-1;
        for(unsigned n=0;n<128;n++) {
            int v=-999; uint8_t canonical=255;
            assert(cm_knob_decode((cm_knob)k,n,&v) && v==decoded(k,n));
            assert(v>=prev); prev=v;
            assert(cm_knob_encode((cm_knob)k,v,&canonical) && canonical==encoded(k,v));
            int again; assert(cm_knob_decode((cm_knob)k,canonical,&again) && again==v);
            if(k==0)assert(canonical==n);
        }
        assert(prev==hi[k]);
        for(int v=lo[k];v<=hi[k];v++) {
            uint8_t n=255; int again;
            assert(cm_knob_encode((cm_knob)k,v,&n) && n==encoded(k,v));
            assert(cm_knob_decode((cm_knob)k,n,&again));
            assert(abs(again-v)<=(k==0?1:0)); losses[k]+=(again!=v);
        }
        uint8_t n=255; int v=999;
        assert(!cm_knob_encode((cm_knob)k,lo[k]-1,&n) && n==255);
        assert(!cm_knob_encode((cm_knob)k,hi[k]+1,&n) && n==255);
        assert(!cm_knob_decode((cm_knob)k,128,&v) && v==999);
        assert(!cm_knob_decode((cm_knob)k,UINT_MAX,&v) && v==999);
    }
    assert(losses[0]==53 && !losses[1] && !losses[2]);
    printf("mapping: 384 codes, 403 physical values; inexact BPM=%u, warp=%u, variation=%u\n",losses[0],losses[1],losses[2]);
}
static unsigned exercise(void) {
    unsigned blocks=0, sounding=0, noops=0;
    const uint32_t seeds[]={0,17,UINT32_MAX};
    for(unsigned p=0;p<3;p++)for(unsigned j=0;j<3;j++) {
        cm_state a,b; cm_reset(&a,seeds[j],p); cm_start(&a); b=a;
        for(unsigned n=0;n<128;n++)for(unsigned k=0;k<3;k++) {
            unsigned code=(n*73u+j*11u+p*7u)%128u;
            int v=decoded(k,code); int before=value(&b,k);
            cm_knob_result result=cm_knob_apply(&a,(cm_knob)k,code);
            assert(result==(v==before?CM_KNOB_UNCHANGED:CM_KNOB_CHANGED));
            direct(&b,k,v);
            assert(!memcmp(&a,&b,sizeof a));
            cm_knob_readback out;
            assert(cm_knob_read(&a,(cm_knob)k,&out) && out.applied==v && out.canonical==encoded(k,v));
            /* Canonical echo must be a no-op, with no change to phase or pattern. */
            assert(cm_knob_apply(&a,(cm_knob)k,out.canonical)==CM_KNOB_UNCHANGED);
            assert(!memcmp(&a,&b,sizeof a)); ++noops;
            assert(cm_knob_apply(&a,(cm_knob)k,128)==CM_KNOB_REJECT);
            assert(cm_knob_apply(&a,(cm_knob)99,code)==CM_KNOB_REJECT);
            assert(!memcmp(&a,&b,sizeof a));
            int16_t x[1200],y[1200];
            cm_render(&a,x,1200); cm_render(&b,y,1200);
            assert(!memcmp(x,y,sizeof x) && !memcmp(&a,&b,sizeof a));
            unsigned nz=0;
            for(unsigned i=0;i<1200;i++){nz+=(x[i]!=0);trace=(trace^(uint16_t)x[i])*16777619u;}
            sounding+=(nz!=0); ++blocks;
        }
        cm_stop(&a); cm_stop(&b);
        assert(cm_knob_apply(&a,CM_KNOB_BPM,0)!=CM_KNOB_REJECT); direct(&b,0,40);
        int16_t x[1200]; cm_render(&a,x,1200);
        for(unsigned i=0;i<1200;i++)assert(!x[i]);
        assert(!memcmp(&a,&b,sizeof a));
    }
    assert(blocks==3456 && noops==blocks && sounding>0);
    printf("control: %u exact PCM/state blocks (%u sounding), %u canonical no-ops; trace %08lx\n",blocks,sounding,noops,(unsigned long)trace);
    return blocks;
}
static void contrast(void) {
    static int16_t x[CM_RATE*2u],y[CM_RATE*2u];
    for(unsigned k=0;k<3;k++) {
        cm_state a,b; cm_reset(&a,17,0); cm_start(&a); b=a;
        assert(cm_knob_apply(&a,(cm_knob)k,0)!=CM_KNOB_REJECT);
        assert(cm_knob_apply(&b,(cm_knob)k,127)!=CM_KNOB_REJECT);
        cm_render(&a,x,CM_RATE*2u); cm_render(&b,y,CM_RATE*2u);
        unsigned changed=0;
        for(unsigned i=0;i<CM_RATE*2u;i++)changed+=(x[i]!=y[i]);
        assert(changed>CM_RATE/2u);
        printf("knob %u extremes: %u/%u samples differ\n",k,changed,CM_RATE*2u);
    }
}
int main(void) { mappings(); exercise(); contrast(); return 0; }
