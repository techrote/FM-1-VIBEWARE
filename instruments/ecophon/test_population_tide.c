#include "population_tide.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int16_t a[7001],b[7001];
static uint32_t trace=2166136261u;
static unsigned comparisons;
static unsigned clip(int x,int lo,int hi) {return (unsigned)(x<lo?lo:x>hi?hi:x);}
static void oracle(Eco *e,unsigned goal) {
    int n=0;
    for(unsigned i=0;i<ECO_AGENTS;++i)n+=e->a[i].alive;
    int f=180,s=190,p=60,err=n-(int)goal;
    if(err>1){f=75;s=100;p=160;} else if(err< -1){f=255;s=220;p=0;}
    eco_controls(e,clip(f,e->fertility-12,e->fertility+12),
                 clip(s,e->sharing-12,e->sharing+12),clip(p,e->pressure-12,e->pressure+12),0);
}
static void compare(EcoTide *t,Eco *ref,size_t n,FILE *pcm) {
    eco_tide_render(t,a,n); eco_render(ref,b,n);
    assert(!memcmp(a,b,n*sizeof *a)); assert(!memcmp(&t->perf.core,ref,sizeof *ref));
    for(size_t i=0;i<n;++i) {
        unsigned v=(uint16_t)a[i];
        trace=(trace^(v&255u))*16777619u; trace=(trace^(v>>8))*16777619u;
        if(pcm) {assert(fputc(v&255u,pcm)!=EOF);assert(fputc(v>>8,pcm)!=EOF);}
    }
    ++comparisons;
}
static void score(unsigned seed,unsigned preset,FILE *pcm) {
    EcoTide t={0}; Eco ref;
    assert(eco_tide_reset(&t,seed,preset)); eco_reset(&ref,seed,preset);
    assert(eco_tide_score(&t));
    const unsigned sizes[]={1,239,997,2400,7001};
    for(unsigned block=0;block<320;++block) {
        if(block>=40)oracle(&ref,block<120?5:block<220?3:6);
        size_t left=2400; unsigned i=block;
        while(left) {size_t n=sizes[i++%5];if(n>left)n=left;compare(&t,&ref,n,pcm);left-=n;}
    }
    assert(!t.mode&&t.completed==320&&t.goal==6);
    compare(&t,&ref,7001,NULL);
}
static void live(unsigned seed,unsigned preset) {
    EcoTide t={0}; Eco ref;
    assert(eco_tide_reset(&t,seed,preset)); eco_reset(&ref,seed,preset);
    assert(eco_perf_capture(&t.perf,0)); assert(eco_tide_start(&t,1));
    oracle(&ref,1); compare(&t,&ref,17,NULL);
    assert(!eco_tide_start(&t,0)&&!eco_tide_start(&t,9));
    assert(!eco_tide_recall(&t,1)&&!eco_tide_manual(&t,256,0,0,0));
    assert(t.mode==1&&t.goal==1&&t.remaining==2383);
    assert(eco_tide_start(&t,8)); assert(t.remaining==2383);
    compare(&t,&ref,2383,NULL); oracle(&ref,8); compare(&t,&ref,2400,NULL);
    assert(eco_perf_capture(&t.perf,1)&&t.mode==1);
    assert(eco_tide_manual(&t,10,20,30,1)); eco_controls(&ref,10,20,30,1);
    assert(!t.mode&&!eco_tide_score(&t)&&!eco_tide_start(&t,2)); compare(&t,&ref,7001,NULL);
    assert(eco_tide_manual(&t,10,20,30,0)); eco_controls(&ref,10,20,30,0);
    assert(eco_tide_start(&t,3)); assert(eco_tide_recall(&t,0)&&!t.mode&&t.perf.memory.active);
    assert(eco_tide_start(&t,5)&&!t.perf.memory.active);
    assert(eco_tide_arc(&t)&&!t.mode&&t.perf.arc.active);
    assert(eco_tide_score(&t)&&!t.perf.arc.active);
    eco_tide_panic(&t); assert(!t.mode&&!eco_tide_score(&t)&&!eco_tide_start(&t,5));
    eco_tide_render(&t,a,7001); for(unsigned i=0;i<7001;++i)assert(a[i]==0);
    assert(eco_tide_reset(&t,seed,preset)); eco_reset(&ref,seed,preset);
    assert(t.perf.memory.valid==3); compare(&t,&ref,7001,NULL);
}
static int16_t full[320u*2400u+777u];
static void cross_boundaries(void) {
    EcoTide t={0}; Eco ref;
    assert(eco_tide_reset(&t,42,0)); eco_reset(&ref,42,0); assert(eco_tide_score(&t));
    for(unsigned block=0;block<320;++block) {
        if(block>=40)oracle(&ref,block<120?5:block<220?3:6);
        eco_render(&ref,full+block*2400u,2400);
    }
    eco_render(&ref,full+320u*2400u,777);
    const unsigned sizes[]={1,7001,2399,17,4801};
    size_t pos=0; unsigned i=0;
    while(pos<sizeof full/sizeof *full) {
        size_t n=sizes[i++%5],left=sizeof full/sizeof *full-pos;
        if(n>left)n=left;
        eco_tide_render(&t,a,n);assert(!memcmp(a,full+pos,n*sizeof *a));pos+=n;
    }
    assert(!memcmp(&t.perf.core,&ref,sizeof ref)&&!t.mode&&t.completed==320);
}
int main(int argc,char **argv) {
    FILE *pcm=argc==2?fopen(argv[1],"wb"):NULL; assert(argc==1||pcm);
    for(unsigned p=0;p<3;++p)for(unsigned seed=1;seed<=3;++seed){score(seed,p,NULL);live(seed,p);}
    cross_boundaries(); score(42,0,pcm); if(pcm)assert(!fclose(pcm));
    printf("PASS %u exact PCM/core comparisons, 10 scores, 9 live cases, cross-boundary score PASS, trace %08x, extra state %zu B\n",comparisons,(unsigned)trace,sizeof(EcoTide)-sizeof(EcoPerformance));
    return 0;
}
