#include "reservoir.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
static int16_t pcm[24000], split[24000];
static uint32_t hash(const int16_t *p,size_t n){uint32_t h=2166136261u;for(size_t i=0;i<n;++i){h^=(uint16_t)p[i];h*=16777619u;}return h;}
static void balance(const Reservoir *s){
    assert(s->injected==s->leaked+s->drained+reservoir_contained(s));
    for(unsigned i=0;i<RESERVOIR_CELLS;++i){assert(s->energy[i]<=RESERVOIR_CAPACITY);assert(s->voice[i]<=32767u && s->amplitude[i]<=32767u);}
    assert(s->clipped==0u);
}
static void run(Reservoir *s,unsigned seconds){for(unsigned i=0;i<seconds;++i){reservoir_render(s,pcm,24000);balance(s);}}
int main(void){
    Reservoir a,b;uint32_t signatures[RESERVOIR_SCENES];
    for(unsigned scene=0;scene<RESERVOIR_SCENES;++scene){
        reservoir_reset(&a,0x537e11u,scene);reservoir_note_on(&a,48,100);b=a;
        reservoir_render(&a,pcm,24000);size_t pos=0;
        while(pos<24000u){size_t n=(pos*11u+59u)%497u+1u;if(n>24000u-pos)n=24000u-pos;reservoir_render(&b,split+pos,n);pos+=n;}
        assert(memcmp(pcm,split,sizeof pcm)==0);assert(memcmp(&a,&b,sizeof a)==0);balance(&a);
        signatures[scene]=hash(pcm,24000);for(unsigned j=0;j<scene;++j)assert(signatures[j]!=signatures[scene]);
        int peak=0;uint64_t square=0;
        for(unsigned i=0;i<24000u;++i){int v=pcm[i];if(v<0)v=-v;if(v>peak)peak=v;square+=(uint64_t)((int32_t)pcm[i]*pcm[i]);}
        assert(peak>1000 && peak<20000);assert(square>24000u*100u*100u);
        for(unsigned step=0;step<80u;++step){
            reservoir_controls(&a,step&1u?UINT_MAX:0u,step&2u?127u:0u,step&4u?127u:0u);
            reservoir_scene(&a,(scene+step)%RESERVOIR_SCENES);
            reservoir_note_on(&a,step&1u?0u:UINT_MAX,step&2u?UINT_MAX:1u);
            if(step%7u==0u)reservoir_perturb(&a,UINT_MAX);
            run(&a,1);
        }
        reservoir_panic(&a);balance(&a);reservoir_render(&a,pcm,24000);
        for(unsigned i=0;i<24000u;++i)assert(pcm[i]==0);
        assert(!a.held && a.muted && reservoir_contained(&a)==0u);
        printf("scene %u hash %08x peak %d state %zu bytes\n",scene,signatures[scene],peak,sizeof a);
    }
    /* Closed valves stop transfer after macro settling. Pump input still
     * accumulates and is rejected at finite capacity rather than wrapping. */
    reservoir_reset(&a,7,2);reservoir_controls(&a,127,0,127);reservoir_note_on(&a,48,127);run(&a,3);
    uint32_t transfers=a.transfers;uint64_t rejected=a.rejected;run(&a,3);
    assert(a.transfers==transfers && a.rejected>rejected);
    reservoir_controls(&a,72,100,75);run(&a,3);assert(a.transfers>transfers);
    reservoir_freeze(&a,1);uint32_t contained=reservoir_contained(&a);uint64_t injected=a.injected;
    run(&a,2);assert(reservoir_contained(&a)==contained && a.injected==injected);
    reservoir_freeze(&a,0);reservoir_note_off(&a,60);assert(a.held);
    reservoir_note_off(&a,48);assert(!a.held);run(&a,250);assert(reservoir_contained(&a)==0u);
    /* Repeated siphons emerge from fill/drain thresholds, without a step clock. */
    reservoir_reset(&a,7,2);reservoir_note_on(&a,48,100);run(&a,30);assert(a.siphon_events>6u);
    printf("siphon events in 30s: %u; exact balance: %llu=%llu+%llu+%u\n",a.siphon_events,(unsigned long long)a.injected,(unsigned long long)a.leaked,(unsigned long long)a.drained,reservoir_contained(&a));
    reservoir_panic(&a);balance(&a);reservoir_perturb(&a,100);run(&a,1);assert(!a.muted);
    reservoir_controls(&a,UINT_MAX,UINT_MAX,UINT_MAX);assert(a.target[0]==127u && a.target[1]==127u && a.target[2]==127u);
    unsigned old=a.scene;reservoir_scene(&a,UINT_MAX);assert(a.scene==old);reservoir_render(&a,NULL,0);
    puts("RESERVOIR PASS: partition, six scenes, exact conservation, bounded stress, backpressure, recovery, siphons, freeze, panic");
    return 0;
}
