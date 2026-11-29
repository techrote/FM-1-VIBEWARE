#include "target_performance.h"
#include "rate.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#define SCORE_SAMPLES (32u*ECO_RATE)
#define SCORE_FRAMES (32u*44100u)
static int16_t native[SCORE_SAMPLES];
static uint32_t trace=2166136261u;
static unsigned long comparisons;
static void equal_sample(int16_t actual,int16_t expected) {
    assert(actual==expected);
    unsigned u=(uint16_t)actual;
    trace=(trace^(u&255u))*16777619u; trace=(trace^(u>>8))*16777619u;
    ++comparisons;
}
static void score(unsigned preset) {
    EcoTargetPerformance t={0}; VwRate rate={0}; EcoTide ref={0};
    assert(eco_target_reset(&t,42,preset)); assert(eco_tide_reset(&ref,42,preset));
    assert(eco_tide_score(&t.tide)&&eco_tide_score(&ref));
    assert(eco_target_play(&t,1)==ECO_EDIT_CHANGED);
    eco_tide_render(&ref,native,SCORE_SAMPLES);
    for(unsigned i=0;i<SCORE_FRAMES;++i)
        equal_sample(vw_rate_step(&rate,eco_target_next,&t),native[(i*80u)/147u]);
    assert(!memcmp(&t.tide.perf.core,&ref.perf.core,sizeof(Eco)));
    assert(!t.tide.mode&&t.tide.completed==320);
}
static void baseline(unsigned preset) {
    EcoTargetPerformance t={0}; VwRate rate={0}; Eco ref;
    assert(eco_target_reset(&t,17,preset)); assert(eco_target_play(&t,1)==ECO_EDIT_CHANGED);
    eco_reset(&ref,17,preset==3?0:preset);
    if(preset==3)eco_controls(&ref,180,200,40,1);
    eco_render(&ref,native,ECO_RATE);
    for(unsigned i=0;i<44100u;++i)
        equal_sample(vw_rate_step(&rate,eco_target_next,&t),native[i*80u/147u]);
    assert(!memcmp(&t.tide.perf.core,&ref,sizeof ref));
}
static void boundary(unsigned phase) {
    EcoTargetPerformance t={0}; VwRate rate={0};
    assert(eco_target_reset(&t,42,0)); assert(eco_tide_score(&t.tide));
    assert(eco_target_play(&t,1)==ECO_EDIT_CHANGED);
    for(unsigned i=0;i<phase+5001u;++i)(void)vw_rate_step(&rate,eco_target_next,&t);
    EcoTargetPerformance snapshot=t; VwRate before=rate;
    assert(eco_target_play(&t,1)==ECO_EDIT_UNCHANGED);
    assert(!memcmp(&t,&snapshot,sizeof t)&&!memcmp(&rate,&before,sizeof rate));
    assert(eco_target_play(&t,0)==ECO_EDIT_CHANGED); vw_rate_clear(&rate);
    for(unsigned i=0;i<317u;++i)equal_sample(vw_rate_step(&rate,eco_target_next,&t),0);
    snapshot.playing=0; assert(!memcmp(&t,&snapshot,sizeof t));
    assert(eco_target_play(&t,1)==ECO_EDIT_CHANGED); vw_rate_clear(&rate);
    snapshot.playing=1;
    for(unsigned i=0;i<147u;++i){
        int16_t expected;
        if(i==0||i*80u/147u!=(i-1u)*80u/147u) {
            eco_tide_render(&snapshot.tide,&native[i],1);
        } else native[i]=native[i-1u];
        expected=native[i]; equal_sample(vw_rate_step(&rate,eco_target_next,&t),expected);
    }
    assert(!memcmp(&t.tide.perf.core,&snapshot.tide.perf.core,sizeof(Eco)));
    eco_target_panic(&t); vw_rate_clear(&rate);
    assert(eco_target_play(&t,1)==ECO_EDIT_INVALID);
    for(unsigned i=0;i<317u;++i)equal_sample(vw_rate_step(&rate,eco_target_next,&t),0);
    assert(!t.playing&&!t.tide.mode&&t.tide.perf.core.muted);
    assert(eco_target_reset(&t,42,0)); vw_rate_clear(&rate);
    assert(eco_target_play(&t,1)==ECO_EDIT_CHANGED); vw_rate_clear(&rate);
    Eco reset; eco_reset(&reset,42,0); eco_render(&reset,native,80);
    for(unsigned i=0;i<147u;++i)equal_sample(vw_rate_step(&rate,eco_target_next,&t),native[i*80u/147u]);
}
static void edits(unsigned preset) {
    EcoTargetPerformance t={0}; assert(eco_target_reset(&t,42,preset));
    assert(eco_target_play(&t,1)==ECO_EDIT_CHANGED);
    assert(eco_tide_start(&t.tide,1));
    for(unsigned i=0;i<2401u;++i)(void)eco_target_next(&t);
    EcoTargetPerformance saved=t;
    const Eco *e=&t.tide.perf.core;
    unsigned f=e->fertility,s=e->sharing,p=e->pressure;
    assert(eco_target_xy(&t,f,p)==ECO_EDIT_UNCHANGED);
    assert(eco_target_edit(&t,ECO_FIELD_SHARING,0,1)==ECO_EDIT_UNCHANGED);
    assert(eco_target_edit(&t,ECO_FIELD_PRESSURE,256,0)==ECO_EDIT_INVALID);
    assert(eco_target_edit(&t,(EcoField)3,0,0)==ECO_EDIT_INVALID);
    assert(eco_target_xy(&t,256,p)==ECO_EDIT_INVALID);
    assert(!memcmp(&t,&saved,sizeof t));
    assert(eco_target_edit(&t,ECO_FIELD_FERTILITY,INT32_MIN,1)==ECO_EDIT_CHANGED);
    assert(!t.tide.mode&&e->fertility==0&&e->sharing==s&&e->pressure==p);
    assert(eco_target_edit(&t,ECO_FIELD_FERTILITY,INT32_MAX,1)==ECO_EDIT_CHANGED);
    assert(e->fertility==255);
    assert(eco_target_xy(&t,23,249)==ECO_EDIT_CHANGED);
    assert(e->fertility==23&&e->pressure==249&&e->sharing==s);
    Eco expected=saved.tide.perf.core; eco_controls(&expected,23,s,249,0);
    for(unsigned i=0;i<2401u;++i){int16_t x; eco_render(&expected,&x,1); equal_sample(eco_target_next(&t),x);}
    assert(!memcmp(e,&expected,sizeof expected));
}
static unsigned long automation_cases;
static void pair(EcoTargetPerformance *t,VwRate *rate,EcoTargetPerformance *ref,VwRate *rr,unsigned frames) {
    for(unsigned i=0;i<frames;++i)
        equal_sample(vw_rate_step(rate,eco_target_next,t),vw_rate_step(rr,eco_target_next,ref));
    assert(!memcmp(t,ref,sizeof *t)&&!memcmp(rate,rr,sizeof *rate));
    EcoTargetView v=eco_target_view(t); const Eco *e=&ref->tide.perf.core;
    unsigned living=0; for(unsigned i=0;i<ECO_AGENTS;++i)living+=e->a[i].alive!=0;
    assert(v.ticks==e->ticks&&v.living==living&&v.fertility==e->fertility&&v.sharing==e->sharing&&v.pressure==e->pressure);
    assert(v.frozen==e->ablation&&v.playing==ref->playing&&v.running==ref->tide.perf.memory.running);
    assert(!memcmp(v.resource,e->resource,sizeof v.resource));
    ++automation_cases;
}
static void automation(unsigned preset,unsigned phase) {
    EcoTargetPerformance t={0},ref={0}; VwRate rate={0},rr={0};
    assert(eco_target_reset(&t,42,preset)&&eco_target_reset(&ref,42,preset));
    assert(eco_target_play(&t,1)==ECO_EDIT_CHANGED&&eco_target_play(&ref,1)==ECO_EDIT_CHANGED);
    pair(&t,&rate,&ref,&rr,phase+1u);
    assert(eco_target_automation(&t,ECO_AUTO_LIVE,5)==ECO_EDIT_CHANGED&&eco_tide_start(&ref.tide,5));
    pair(&t,&rate,&ref,&rr,4511u);
    EcoTargetView v=eco_target_view(&t); assert(v.mode==ECO_AUTO_LIVE&&v.goal==5&&v.remaining==ref.tide.remaining);
    assert(eco_target_automation(&t,ECO_AUTO_LIVE,5)==ECO_EDIT_UNCHANGED);
    assert(eco_target_automation(&t,ECO_AUTO_LIVE,0)==ECO_EDIT_INVALID);
    assert(eco_target_automation(&t,ECO_AUTO_MEMORY,0)==ECO_EDIT_INVALID);
    pair(&t,&rate,&ref,&rr,17u);
    assert(eco_target_automation(&t,ECO_AUTO_LIVE,2)==ECO_EDIT_CHANGED&&eco_tide_start(&ref.tide,2));
    pair(&t,&rate,&ref,&rr,4501u);
    assert(eco_target_automation(&t,ECO_AUTO_SCORE,0)==ECO_EDIT_CHANGED&&eco_tide_score(&ref.tide));
    pair(&t,&rate,&ref,&rr,4511u);
    assert(eco_target_automation(&t,ECO_AUTO_SCORE,0)==ECO_EDIT_UNCHANGED);
    assert(eco_target_automation(&t,ECO_AUTO_SCORE,1)==ECO_EDIT_INVALID);
    pair(&t,&rate,&ref,&rr,31u);
    assert(eco_target_automation(&t,ECO_AUTO_ARC,0)==ECO_EDIT_CHANGED&&eco_tide_arc(&ref.tide));
    pair(&t,&rate,&ref,&rr,4511u);
    assert(eco_target_view(&t).mode==ECO_AUTO_ARC&&eco_target_view(&t).completed==ref.tide.perf.arc.completed);
    assert(eco_target_automation(&t,ECO_AUTO_ARC,0)==ECO_EDIT_UNCHANGED);
    assert(eco_target_automation(&t,ECO_AUTO_HOLD,0)==ECO_EDIT_CHANGED);
    eco_tide_stop(&ref.tide); eco_perf_cancel(&ref.tide.perf);
    assert(eco_target_automation(&t,ECO_AUTO_HOLD,0)==ECO_EDIT_UNCHANGED);
    pair(&t,&rate,&ref,&rr,4511u);
    assert(eco_target_view(&t).mode==ECO_AUTO_HOLD&&eco_target_view(&t).playing);
    assert(eco_target_automation(&t,ECO_AUTO_SCORE,0)==ECO_EDIT_CHANGED&&eco_tide_score(&ref.tide));
    assert(eco_target_play(&t,0)==ECO_EDIT_CHANGED&&eco_target_play(&ref,0)==ECO_EDIT_CHANGED);
    vw_rate_clear(&rate); vw_rate_clear(&rr); pair(&t,&rate,&ref,&rr,317u);
    assert(eco_target_view(&t).mode==ECO_AUTO_SCORE&&!eco_target_view(&t).playing);
    assert(eco_target_play(&t,1)==ECO_EDIT_CHANGED&&eco_target_play(&ref,1)==ECO_EDIT_CHANGED);
    vw_rate_clear(&rate); vw_rate_clear(&rr); pair(&t,&rate,&ref,&rr,517u);
    eco_target_panic(&t); eco_target_panic(&ref); vw_rate_clear(&rate); vw_rate_clear(&rr);
    assert(eco_target_automation(&t,ECO_AUTO_LIVE,5)==ECO_EDIT_INVALID);
    assert(eco_target_automation(&t,ECO_AUTO_HOLD,0)==ECO_EDIT_INVALID);
    pair(&t,&rate,&ref,&rr,317u);
    assert(!eco_target_view(&t).running&&!eco_target_view(&t).playing);
    assert(eco_target_reset(&t,42,3)&&eco_target_reset(&ref,42,3));
    assert(eco_target_automation(&t,ECO_AUTO_LIVE,5)==ECO_EDIT_INVALID);
    assert(eco_target_automation(&t,ECO_AUTO_ARC,0)==ECO_EDIT_INVALID);
    assert(eco_target_automation(&t,ECO_AUTO_SCORE,0)==ECO_EDIT_INVALID);
    assert(eco_target_view(&t).frozen);
    pair(&t,&rate,&ref,&rr,17u);
}
/* Separate scalar oracle: manually interpolate each 2,400-source-sample
 * habitat block, then use the existing converter only to compare PCM. */
typedef struct {
    Eco core;
    unsigned origin[3],dest[3],steps,left,active;
} MemoryOracle;
static void memory_arm(MemoryOracle *o,const unsigned dest[3]) {
    o->origin[0]=o->core.fertility; o->origin[1]=o->core.sharing; o->origin[2]=o->core.pressure;
    memcpy(o->dest,dest,sizeof o->dest); o->steps=0; o->left=0; o->active=1;
}
static int16_t memory_next(void *ctx) {
    MemoryOracle *o=ctx;
    if(o->active) {
        if(!o->left) {
            unsigned v[3]; ++o->steps;
            for(unsigned i=0;i<3u;++i) v[i]=(o->origin[i]*(40u-o->steps)+o->dest[i]*o->steps)/40u;
            eco_controls(&o->core,v[0],v[1],v[2],0); o->left=2400u;
        }
        if(!--o->left&&o->steps==40u) o->active=0;
    }
    int16_t sample; eco_render(&o->core,&sample,1); return sample;
}
static void memory_compare(EcoTargetPerformance *t,VwRate *r,MemoryOracle *o,VwRate *rr,unsigned frames) {
    for(unsigned i=0;i<frames;++i)
        equal_sample(vw_rate_step(r,eco_target_next,t),vw_rate_step(rr,memory_next,o));
    assert(!memcmp(&t->tide.perf.core,&o->core,sizeof(Eco)));
    assert(r->phase==rr->phase&&r->sample==rr->sample&&r->valid==rr->valid);
    EcoTargetView v=eco_target_view(t);
    assert(v.mode==(o->active?ECO_AUTO_MEMORY:ECO_AUTO_HOLD));
    if(o->active) assert(v.remaining==o->left&&v.completed==o->steps-(o->left!=0));
}
static void memory_journey(unsigned preset,unsigned offset) {
    const unsigned a[3]={0,0,255}, b[3]={255,220,0}, manual[3]={150,240,70};
    unsigned captured[3];
    EcoTargetPerformance t={0}; VwRate rate={0},rr={0}; MemoryOracle o={0};
    assert(eco_target_reset(&t,42,preset));
    assert(eco_target_memory_recall(&t,0)==ECO_EDIT_INVALID);
    assert(eco_target_memory_capture(&t,2)==ECO_EDIT_INVALID);
    assert(eco_target_apply(&t,a[0],a[1],a[2])!=ECO_EDIT_INVALID);
    assert(eco_target_memory_capture(&t,0)==ECO_EDIT_CHANGED);
    EcoTargetPerformance before=t;
    assert(eco_target_memory_capture(&t,0)==ECO_EDIT_UNCHANGED&&!memcmp(&t,&before,sizeof t));
    assert(eco_target_apply(&t,b[0],b[1],b[2])!=ECO_EDIT_INVALID);
    assert(eco_target_memory_capture(&t,1)==ECO_EDIT_CHANGED);
    assert(eco_target_reset(&t,42,preset)); eco_reset(&o.core,42,preset);
    EcoTargetMemoryView mv=eco_target_memory_view(&t);
    assert(mv.valid==3u&&mv.slots[0].p==255u&&mv.slots[1].f==255u&&mv.slots[1].s==220u);
    assert(eco_target_play(&t,1)==ECO_EDIT_CHANGED);
    memory_compare(&t,&rate,&o,&rr,offset+1u);
    assert(eco_target_memory_recall(&t,0)==ECO_EDIT_CHANGED); memory_arm(&o,a);
    memory_compare(&t,&rate,&o,&rr,88201u);
    captured[0]=o.core.fertility; captured[1]=o.core.sharing; captured[2]=o.core.pressure;
    EcoArc arc=t.tide.perf.arc; unsigned remaining=t.tide.perf.memory_remaining;
    assert(eco_target_memory_capture(&t,0)==ECO_EDIT_CHANGED);
    assert(!memcmp(&arc,&t.tide.perf.arc,sizeof arc)&&remaining==t.tide.perf.memory_remaining);
    mv=eco_target_memory_view(&t);
    assert(mv.slots[0].f==captured[0]&&mv.slots[0].s==captured[1]&&mv.slots[0].p==captured[2]);
    memory_compare(&t,&rate,&o,&rr,88299u);
    assert(!o.active&&eco_target_mode(&t)==ECO_AUTO_HOLD);
    assert(eco_target_memory_recall(&t,1)==ECO_EDIT_CHANGED); memory_arm(&o,b);
    memory_compare(&t,&rate,&o,&rr,31001u);
    assert(eco_target_memory_recall(&t,1)==ECO_EDIT_CHANGED); memory_arm(&o,b);
    memory_compare(&t,&rate,&o,&rr,10001u);
    assert(eco_target_play(&t,0)==ECO_EDIT_CHANGED); vw_rate_clear(&rate); vw_rate_clear(&rr);
    before=t;
    for(unsigned i=0;i<317u;++i) equal_sample(vw_rate_step(&rate,eco_target_next,&t),0);
    assert(!memcmp(&t,&before,sizeof t));
    assert(eco_target_play(&t,1)==ECO_EDIT_CHANGED); vw_rate_clear(&rate); vw_rate_clear(&rr);
    memory_compare(&t,&rate,&o,&rr,176500u);
    assert(!o.active);
    assert(eco_target_memory_recall(&t,0)==ECO_EDIT_CHANGED); memory_arm(&o,captured);
    memory_compare(&t,&rate,&o,&rr,176500u);
    assert(!o.active&&o.core.fertility==captured[0]&&o.core.sharing==captured[1]&&o.core.pressure==captured[2]);
    assert(eco_target_memory_recall(&t,1)==ECO_EDIT_CHANGED); memory_arm(&o,b);
    memory_compare(&t,&rate,&o,&rr,917u);
    assert(eco_target_apply(&t,manual[0],manual[1],manual[2])==ECO_EDIT_CHANGED);
    eco_controls(&o.core,manual[0],manual[1],manual[2],0); o.active=0;
    memory_compare(&t,&rate,&o,&rr,4411u);
    assert(eco_target_automation(&t,ECO_AUTO_ARC,0)==ECO_EDIT_CHANGED);
    assert(eco_target_memory_recall(&t,0)==ECO_EDIT_CHANGED&&!t.tide.perf.arc.active); memory_arm(&o,captured);
    memory_compare(&t,&rate,&o,&rr,4411u);
    assert(eco_target_automation(&t,ECO_AUTO_HOLD,0)==ECO_EDIT_CHANGED); o.active=0;
    memory_compare(&t,&rate,&o,&rr,4411u);
    eco_target_panic(&t); vw_rate_clear(&rate);
    assert(eco_target_memory_capture(&t,0)==ECO_EDIT_INVALID&&eco_target_memory_recall(&t,0)==ECO_EDIT_INVALID);
    for(unsigned i=0;i<317u;++i) equal_sample(vw_rate_step(&rate,eco_target_next,&t),0);
    assert(eco_target_reset(&t,42,3));
    assert(eco_target_memory_view(&t).valid==3u&&eco_target_memory_recall(&t,1)==ECO_EDIT_INVALID);
    assert(eco_target_reset(&t,42,preset)&&eco_target_memory_recall(&t,1)==ECO_EDIT_CHANGED);
}
int main(void) {
    for(unsigned p=0;p<4;++p)baseline(p);
    for(unsigned p=0;p<3;++p){score(p); edits(p);}
    for(unsigned p=0;p<147;++p)boundary(p);
    printf("PASS %lu exact PCM frames; 3 full target-rate scores, 4 baseline presets, 147 gate/cache phases, applied edits; trace %08x; extra state %zu B\n",comparisons,(unsigned)trace,sizeof(EcoTargetPerformance)-sizeof(EcoTide));
    comparisons=0; trace=2166136261u;
    for(unsigned p=0;p<3u;++p) for(unsigned phase=0;phase<147u;++phase) automation(p,phase);
    printf("PASS %lu automation/readback cases, %lu exact PCM frames; trace %08x; view %zu B\n",automation_cases,comparisons,(unsigned)trace,sizeof(EcoTargetView));
    comparisons=0; trace=2166136261u;
    for(unsigned p=0;p<3u;++p) for(unsigned offset=0;offset<147u;offset+=37u) memory_journey(p,offset);
    printf("PASS 12 target-rate habitat memory journeys, %lu exact PCM frames; trace %08x; slots view %zu B\n",comparisons,(unsigned)trace,sizeof(EcoTargetMemoryView));
}
