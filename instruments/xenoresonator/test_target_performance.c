#include "target_performance.h"
#include "rate.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Independent rational-index oracle: render required source frames in batches,
 * then sample-hold floor(output_index*80/147). Cached samples survive ordinary
 * events, but not explicit reset/panic. No shared rate implementation in oracle. */
typedef struct {
    Xeno core;
    XenoSamplePerformance perf;
    uint32_t output, generated;
    int16_t cached;
} Oracle;
static uint32_t trace=2166136261u, comparisons, sounding, silent;
static void compare(XenoTargetPerformance *t,VwRate *r,Oracle *o,unsigned count) {
    int16_t pcm[1024];
    assert(count && count<=1024u);
    uint32_t first=o->generated;
    uint32_t required=((o->output+count-1u)*80u)/147u+1u;
    assert(required>=first && required-first<=1024u);
    xeno_performance_render(&o->perf,&o->core,pcm,required-first);
    for(unsigned i=0;i<count;++i) {
        uint32_t ix=((o->output+i)*80u)/147u;
        int16_t expected=ix<first?o->cached:pcm[ix-first];
        int16_t actual=vw_rate_step(r,xeno_target_next,t);
        assert(actual==expected && actual>-24000 && actual<24000);
        sounding+=actual!=0; silent+=actual==0; ++comparisons;
        trace=(trace^(uint16_t)actual)*16777619u;
    }
    if(required>first) o->cached=pcm[required-first-1u];
    o->generated=required;o->output+=count;
    assert(!memcmp(&t->core,&o->core,sizeof t->core));
    assert(t->perf.morph.active==o->perf.morph.active);
    assert(t->perf.morph.remaining==o->perf.morph.remaining);
    assert(t->perf.morph.elapsed==o->perf.morph.elapsed);
    assert(t->perf.morph.position==o->perf.morph.position);
    assert(r->phase==(o->output*80u)%147u);
}
static void clear(VwRate *r,Oracle *o) {
    vw_rate_clear(r); o->output=o->generated=0;o->cached=0;
}
static void trial(unsigned material,unsigned phase,unsigned seed) {
    XenoTargetPerformance t={0}; VwRate r={0}; Oracle o={0};
    assert(xeno_performance_reset(&t.perf,&t.core,seed,material));
    assert(xeno_performance_reset(&o.perf,&o.core,seed,material));
    assert(xeno_memory_store(&t.perf.bank,1,(material+1u)%XENO_PRESETS,125,0,127));
    o.perf.bank=t.perf.bank;
    xeno_strike(&t.core,48+seed,110); xeno_strike(&o.core,48+seed,110);
    assert(xeno_performance_recall(&t.perf,&t.core,1,17));
    assert(xeno_performance_recall(&o.perf,&o.core,1,17));
    /* 441 output frames are exactly 240 source frames, then visit every phase. */
    compare(&t,&r,&o,441u+phase);
    assert(t.perf.morph.active && t.core.held);
    assert(xeno_performance_edit(&t.perf,&t.core,XENO_EDIT_DAMPING,0,1)==1);
    assert(xeno_performance_xy(&t.perf,&t.core,128,0)==0);
    compare(&t,&r,&o,137);
    unsigned e=(t.core.excitation+1u)%128u,c=(t.core.coupling+1u)%128u;
    assert(xeno_performance_xy(&t.perf,&t.core,e,c)==2);
    xeno_sample_morph_cancel(&o.perf.morph);xeno_controls(&o.core,e,o.core.damping,c);
    assert(!t.perf.morph.active && t.core.held);
    compare(&t,&r,&o,257);
    assert(xeno_performance_recall(&t.perf,&t.core,1,17));
    assert(xeno_performance_recall(&o.perf,&o.core,1,17));
    compare(&t,&r,&o,223);
    unsigned m=(t.core.material+1u)%XENO_PRESETS;
    assert(xeno_performance_edit(&t.perf,&t.core,XENO_EDIT_MATERIAL,(int32_t)m-(int32_t)t.core.material,1)==2);
    xeno_sample_morph_cancel(&o.perf.morph);xeno_material(&o.core,m);
    compare(&t,&r,&o,257);
    xeno_release(&t.core);xeno_release(&o.core);
    assert(!t.core.held);
    compare(&t,&r,&o,147);
    /* Every trial hits its designated phase again before panic. */
    unsigned align=(phase+147u-o.output%147u)%147u;
    if(align)compare(&t,&r,&o,align);
    assert(r.phase==(phase*80u)%147u);
    xeno_performance_panic(&t.perf,&t.core);xeno_performance_panic(&o.perf,&o.core);
    clear(&r,&o);uint32_t prior=silent;
    compare(&t,&r,&o,441);assert(silent-prior==441);
    assert(xeno_performance_reset(&t.perf,&t.core,seed,material));
    assert(xeno_performance_reset(&o.perf,&o.core,seed,material));
    clear(&r,&o);xeno_strike(&t.core,60,120);xeno_strike(&o.core,60,120);
    prior=sounding;compare(&t,&r,&o,441);assert(sounding>prior);
}
int main(void) {
    for(unsigned m=0;m<XENO_PRESETS;++m)
        for(unsigned phase=0;phase<147u;++phase)
            for(unsigned seed=1;seed<=2;++seed)trial(m,phase,seed);
    assert(sounding>1000 && silent>=4u*147u*2u*441u);
    printf("%u exact target-rate PCM frames; %u sounding; %u silent; 1176 trials; 147 phases; trace %08lx; state %zu bytes\n",comparisons,sounding,silent,(unsigned long)trace,sizeof(XenoTargetPerformance));
    return 0;
}
