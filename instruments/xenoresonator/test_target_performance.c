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
/* The expected factory catalogue is the authored native audition table.
 * Direct batch-source oracle uses a detached route, not the new factory API. */
static void factory_trial(unsigned material,unsigned index,unsigned steps) {
    static const XenoMaterialPatch expected[6] = {
        {0,54,0,100}, {0,115,92,12}, {1,48,24,65},
        {2,105,0,100}, {2,127,42,14}, {3,118,9,80}
    };
    XenoTargetPerformance t={0}; VwRate r={0}; Oracle o={0};
    assert(xeno_performance_reset(&t.perf,&t.core,17,material));
    assert(xeno_performance_reset(&o.perf,&o.core,17,material));
    assert(xeno_memory_store(&t.perf.bank,0,3,11,22,33));
    assert(xeno_memory_store(&t.perf.bank,1,1,44,55,66));
    o.perf.bank=t.perf.bank;
    xeno_strike(&t.core,60,120); xeno_strike(&o.core,60,120);
    compare(&t,&r,&o,23u+index);
    XenoMaterialPatch dest=expected[index]; XenoMaterialMemory route={0};
    assert(xeno_memory_capture(&route,0,&o.core));
    assert(xeno_memory_store(&route,1,dest.material,dest.excitation,dest.damping,dest.coupling));
    assert(xeno_sample_morph_arm(&o.perf.morph,&o.core,&route,0,127,steps));
    assert(xeno_target_factory(&t,index,steps));
    assert(t.core.held && t.core.note==60 && t.core.velocity==120);
    assert(!xeno_target_factory(&t,6,steps));
    assert(!xeno_target_factory(&t,index,0));
    assert(!xeno_target_factory(&t,index,1201));
    unsigned blocks=0;
    while(t.perf.morph.active) {
        if(blocks && blocks%8u==0) {
            xeno_strike(&t.core,60+blocks%7u,112);
            xeno_strike(&o.core,60+blocks%7u,112);
        }
        compare(&t,&r,&o,257);
        XenoTargetView v=xeno_target_view(&t);
        assert(v.applied.material==o.core.material && v.applied.excitation==o.core.excitation);
        assert(v.applied.damping==o.core.damping && v.applied.coupling==o.core.coupling);
        assert(v.active==o.perf.morph.active && v.position==o.perf.morph.position);
        assert(v.steps==steps && v.elapsed==o.perf.morph.elapsed && v.memory_valid==3);
        assert(v.held==o.core.held && v.note==o.core.note && v.velocity==o.core.velocity);
        for(unsigned i=0;i<XENO_MODES;++i) assert(v.mode[i]==xeno_mode_level(&o.core,i));
        assert(++blocks<1200);
    }
    assert(t.core.material==dest.material && t.core.excitation==dest.excitation);
    assert(t.core.damping==dest.damping && t.core.coupling==dest.coupling);
    assert(t.perf.morph.position==127 && t.perf.morph.elapsed==steps);
    /* Retarget an active factory journey with the existing profile XY axes. */
    assert(xeno_target_factory(&t,(index+1u)%6u,17));
    assert(xeno_memory_capture(&route,0,&o.core));
    dest=expected[(index+1u)%6u];
    assert(xeno_memory_store(&route,1,dest.material,dest.excitation,dest.damping,dest.coupling));
    assert(xeno_sample_morph_arm(&o.perf.morph,&o.core,&route,0,127,17));
    compare(&t,&r,&o,333);
    assert(xeno_target_profile_xy(&t,t.core.excitation,t.core.damping)==1);
    assert(!xeno_target_profile_xy(&t,128,0));
    compare(&t,&r,&o,257);
    unsigned e=(t.core.excitation+13u)%128u,d=(t.core.damping+29u)%128u;
    assert(xeno_target_profile_xy(&t,e,d)==2);
    xeno_sample_morph_cancel(&o.perf.morph); xeno_controls(&o.core,e,d,o.core.coupling);
    assert(!t.perf.morph.active && t.core.held);
    compare(&t,&r,&o,441);
    assert(!memcmp(&t.perf.bank,&o.perf.bank,sizeof t.perf.bank));
    xeno_performance_panic(&t.perf,&t.core); xeno_performance_panic(&o.perf,&o.core);
    clear(&r,&o); uint32_t prior=silent; compare(&t,&r,&o,441); assert(silent-prior==441);
}
int main(void) {
    for(unsigned m=0;m<XENO_PRESETS;++m)
        for(unsigned phase=0;phase<147u;++phase)
            for(unsigned seed=1;seed<=2;++seed)trial(m,phase,seed);
    assert(sounding>1000 && silent>=4u*147u*2u*441u);
    printf("%u exact target-rate PCM frames; %u sounding; %u silent; 1176 trials; 147 phases; trace %08lx; state %zu bytes\n",comparisons,sounding,silent,(unsigned long)trace,sizeof(XenoTargetPerformance));
    trace=2166136261u; comparisons=sounding=silent=0;
    for(unsigned m=0;m<XENO_PRESETS;++m)
        for(unsigned i=0;i<XENO_FACTORY_PATCHES;++i) {
            factory_trial(m,i,1); factory_trial(m,i,37); factory_trial(m,i,1200);
        }
    printf("%u factory PCM frames; %u sounding; %u silent; 72 journeys; trace %08lx; view %zu bytes\n",
        comparisons,sounding,silent,(unsigned long)trace,sizeof(XenoTargetView));
    return 0;
}
