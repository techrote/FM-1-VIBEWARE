#include "sample_performance.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int16_t actual[5003],expected[5003];
static uint32_t trace=2166136261u;
static unsigned comparisons;
static void compare(EcoPerformance *p,Eco *ref,size_t n) {
    eco_perf_render(p,actual,n); eco_render(ref,expected,n);
    assert(!memcmp(actual,expected,n*sizeof *actual));
    assert(!memcmp(&p->core,ref,sizeof *ref));
    for(size_t i=0;i<n;++i) {
        uint16_t s=(uint16_t)actual[i];
        trace=(trace^(s&255u))*16777619u; trace=(trace^(s>>8))*16777619u;
    }
    ++comparisons;
}
static unsigned mix(unsigned a,unsigned b,unsigned n) {
    return (unsigned)((int)a*40+((int)b-(int)a)*(int)n)/40u;
}
static void scenario(unsigned seed,unsigned preset,unsigned offset) {
    EcoPerformance p={0}; Eco ref;
    assert(eco_perf_reset(&p,seed,preset)); eco_reset(&ref,seed,preset);
    assert(eco_perf_capture(&p,0));
    const unsigned target[]={ref.fertility,ref.sharing,ref.pressure};
    assert(eco_perf_manual(&p,0,10,255,0)); eco_controls(&ref,0,10,255,0);
    compare(&p,&ref,offset);
    assert(eco_perf_arc(&p));
    eco_controls(&ref,mix(0,180,1),mix(10,200,1),mix(255,40,1),0);
    compare(&p,&ref,117);
    assert(!eco_perf_recall(&p,1)); assert(p.arc.active);
    assert(!eco_perf_manual(&p,256,0,0,0)); assert(p.arc.active);
    const unsigned origin[]={ref.fertility,ref.sharing,ref.pressure};
    assert(eco_perf_recall(&p,0)); assert(!p.arc.active);
    const unsigned sizes[]={1,257,991,2400,5003};
    for(unsigned step=1;step<=40;++step) {
        eco_controls(&ref,mix(origin[0],target[0],step),mix(origin[1],target[1],step),mix(origin[2],target[2],step),0);
        size_t left=ECO_ARC_FRAMES; unsigned i=step;
        while(left) {
            size_t n=sizes[i++%5]; if(n>left)n=left;
            compare(&p,&ref,n); left-=n;
        }
        if(step==10) assert(eco_perf_capture(&p,0)); /* target detached */
    }
    assert(!p.memory.active&&!p.memory_remaining);
    compare(&p,&ref,5003);
    assert(eco_perf_recall(&p,0));
    assert(eco_perf_manual(&p,42,99,7,1)); eco_controls(&ref,42,99,7,1);
    assert(!eco_perf_arc(&p)&&!eco_perf_recall(&p,0));
    compare(&p,&ref,5003);
    assert(eco_perf_manual(&p,42,99,7,0)); eco_controls(&ref,42,99,7,0);
    assert(eco_perf_recall(&p,0));
    eco_perf_panic(&p); eco_mute(&ref,1);
    assert(!eco_perf_arc(&p)&&!eco_perf_recall(&p,0)&&!eco_perf_manual(&p,1,2,3,0));
    compare(&p,&ref,5003);
    for(size_t i=0;i<5003;++i)assert(actual[i]==0);
    assert(eco_perf_reset(&p,seed,preset)); eco_reset(&ref,seed,preset);
    assert(p.memory.valid==1&&!p.arc.active&&!p.memory.active);
    compare(&p,&ref,5003);
}
#define RECALL_TOTAL (40u*ECO_ARC_FRAMES+777u)
static int16_t long_actual[RECALL_TOTAL],long_expected[RECALL_TOTAL];
static void cross_boundaries(unsigned seed,unsigned preset) {
    EcoPerformance p={0}; Eco ref;
    assert(eco_perf_reset(&p,seed,preset)); eco_reset(&ref,seed,preset);
    unsigned f=ref.fertility,s=ref.sharing,q=ref.pressure;
    assert(eco_perf_capture(&p,0));
    assert(eco_perf_manual(&p,0,255,0,0)); eco_controls(&ref,0,255,0,0);
    assert(eco_perf_recall(&p,0));
    for(unsigned i=1;i<=40;++i) {
        eco_controls(&ref,mix(0,f,i),mix(255,s,i),mix(0,q,i),0);
        eco_render(&ref,long_expected+(i-1)*ECO_ARC_FRAMES,ECO_ARC_FRAMES);
    }
    eco_render(&ref,long_expected+40u*ECO_ARC_FRAMES,777);
    const unsigned sizes[]={1,5003,2399,7001,17,4811};
    size_t pos=0; unsigned i=0;
    while(pos<RECALL_TOTAL) {
        size_t n=sizes[i++%6]; if(n>RECALL_TOTAL-pos)n=RECALL_TOTAL-pos;
        eco_perf_render(&p,long_actual+pos,n); pos+=n;
    }
    assert(!memcmp(long_actual,long_expected,sizeof long_actual));
    assert(!memcmp(&p.core,&ref,sizeof ref));
    assert(!p.memory.active&&!p.memory_remaining);
    for(size_t j=0;j<RECALL_TOTAL;++j) {
        uint16_t v=(uint16_t)long_actual[j];
        trace=(trace^(v&255u))*16777619u; trace=(trace^(v>>8))*16777619u;
    }
}
int main(void) {
    for(unsigned preset=0;preset<3;++preset)
        for(unsigned seed=1;seed<4;++seed) {scenario(seed,preset,1);scenario(seed,preset,239);}
    for(unsigned preset=0;preset<3;++preset)
        for(unsigned seed=1;seed<4;++seed)cross_boundaries(seed,preset);
    printf("PASS %u exact PCM/state partitions, 18 scenarios, 9 complete cross-boundary recalls, trace %08x, extra state %zu B\n",comparisons,(unsigned)trace,sizeof(EcoPerformance)-sizeof(Eco));
}
