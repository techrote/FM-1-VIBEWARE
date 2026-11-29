#include "performance_control.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int16_t a_pcm[1001], b_pcm[1001];
static unsigned checks, changes, audible;
static uint32_t trace = 2166136261u;

static void compare(XenoSamplePerformance *p, Xeno *a, XenoSamplePerformance *q,
                    Xeno *b, unsigned n) {
    xeno_performance_render(p,a,a_pcm,n);
    xeno_performance_render(q,b,b_pcm,n);
    assert(!memcmp(a,b,sizeof *a));
    assert(!memcmp(a_pcm,b_pcm,n*sizeof *a_pcm));
    for (unsigned i=0;i<n;++i) {
        assert(a_pcm[i]>-24000 && a_pcm[i]<24000);
        audible += a_pcm[i]!=0;
        trace=(trace^(uint16_t)a_pcm[i])*16777619u;
    }
    ++checks;
}

static void trial(unsigned material, unsigned seed, unsigned offset, unsigned field) {
    XenoSamplePerformance p={0},q; Xeno a,b;
    assert(xeno_performance_reset(&p,&a,seed,material));
    assert(xeno_memory_store(&p.bank,1,(material+1)%XENO_PRESETS,125,0,127));
    xeno_strike(&a,48+seed,120);
    assert(xeno_performance_recall(&p,&a,1,17));
    xeno_performance_render(&p,&a,a_pcm,offset);
    q=p;b=a;
    XenoMaterialPatch patch=xeno_performance_applied(&a);
    unsigned values[]={patch.material,patch.excitation,patch.damping,patch.coupling};
    unsigned limit=field==0?XENO_PRESETS-1:127;
    assert(xeno_performance_edit(&p,&a,(XenoEdit)field,(int32_t)values[field],0)==1);
    assert(xeno_performance_edit(&p,&a,(XenoEdit)field,(int32_t)limit+1,0)==0);
    assert(xeno_performance_edit(&p,&a,(XenoEdit)field,-1,0)==0);
    assert(xeno_performance_edit(&p,&a,(XenoEdit)field,0,1)==1);
    assert(xeno_performance_edit(&p,&a,(XenoEdit)99,0,0)==0);
    assert(xeno_performance_xy(&p,&a,a.excitation,128)==0);
    assert(xeno_performance_xy(&p,&a,a.excitation,a.coupling)==1);
    assert(!memcmp(&a,&b,sizeof a) && !memcmp(&p,&q,sizeof p));
    compare(&p,&a,&q,&b,137);
    patch=xeno_performance_applied(&a);
    unsigned now[]={patch.material,patch.excitation,patch.damping,patch.coupling};
    unsigned target=now[field]==limit?0:limit;
    int32_t delta=target?INT32_MAX:INT32_MIN;
    assert(xeno_performance_edit(&p,&a,(XenoEdit)field,delta,1)==2);
    now[field]=target;
    xeno_sample_morph_cancel(&q.morph);
    xeno_controls(&b,now[1],now[2],now[3]);
    if(b.material!=now[0]) xeno_material(&b,now[0]);
    assert(!p.morph.active && a.held);
    assert(xeno_performance_edit(&p,&a,(XenoEdit)field,delta,1)==1);
    compare(&p,&a,&q,&b,1001); ++changes;
    assert(xeno_performance_recall(&p,&a,1,17)); q=p;b=a;
    compare(&p,&a,&q,&b,121);
    unsigned e=(a.excitation+1u)%128u,c=(a.coupling+1u)%128u;
    assert(xeno_performance_xy(&p,&a,e,c)==2);
    xeno_sample_morph_cancel(&q.morph); xeno_controls(&b,e,b.damping,c);
    compare(&p,&a,&q,&b,1001); ++changes;
    xeno_performance_panic(&p,&a);xeno_performance_panic(&q,&b);
    compare(&p,&a,&q,&b,1001);
    for(unsigned i=0;i<1001;++i) assert(a_pcm[i]==0);
}
int main(void) {
    const unsigned offsets[]={0,1,119,120,121,359,1001};
    for(unsigned m=0;m<XENO_PRESETS;++m) for(unsigned seed=1;seed<=3;++seed)
        for(unsigned i=0;i<sizeof offsets/sizeof *offsets;++i)
            for(unsigned f=0;f<4;++f) trial(m,seed,offsets[i],f);
    assert(audible>1000);
    printf("%u exact PCM/state blocks; %u effective edits; %u nonzero samples; trace %08lx\n",
        checks,changes,audible,(unsigned long)trace);
    return 0;
}
