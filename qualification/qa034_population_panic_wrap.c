/* QA-034: sequential actual-adapter panic/counter-wrap witness.
 * Extract fm1_app.h from 'enum { CAP=4 };' up to 'static unsigned adjust'
 * into adapter.inc, then compile this file with population.c and voxform.c,
 * -Iplatform/companion -Iplatform/emulator -I<excerpt-dir>, with and
 * without -DPOP_HERALD. Run <exe> <uint32 start> <inject stale 0|1>.
 * Artificial coherent counter seeding is fault injection, not elapsed uptime.
 * Not a concurrent ISR, registered transport, or physical test. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "population_endpoint.h"
#include "population_receipt.h"
#include "population_origin.h"
#include "rate.h"
#define RING_PUBLISH() ((void)0)
static uint32_t fm1_ticks(void){return 0;}
#include "adapter.inc"
static uint64_t digest=UINT64_C(14695981039346656037);
static unsigned render(void){
    unsigned nz=0;
    for(unsigned b=0;b<8;b++){
        int32_t out[512]={0};app_audio(out,256);
        for(unsigned i=0;i<512;i+=2){
            assert(out[i]==out[i+1]);nz+=out[i]!=0;
            uint32_t v=(uint32_t)out[i];
            for(unsigned j=0;j<4;j++){digest^=(v>>(8*j))&255u;digest*=UINT64_C(1099511628211);}
        }
    }
    return nz;
}
static PopAppliedReceipt receipt(void){PopAppliedReceipt r;assert(read_audio_receipt(&r));return r;}
static PopAdmission remote(uint32_t token,unsigned rev){
#ifdef POP_HERALD
    ShEvent e={SH_VERSION,1,SH_CONFLICT,2,1,(uint16_t)rev,0};
    ShPolicy p={SH_ABSTRACT,60,100,0,0};
    return population_companion_submit_herald(token,&e,&p,60);
#else
    (void)rev;vf_plan p;assert(!vf_plan_phonemes(&p,"AA1 IY2 UW1"));
    CvControls c=wanted.controls;c.pitch=60;
    return population_companion_submit_chimera(token,&p,c,60);
#endif
}
static void stale(uint32_t token,int inject){
    if(!inject)return;
    uint32_t w=wr,r=rd,v=wanted.version,s=wanted.serial,c=wanted.cutoff,p=slot,o=overflow,e=event_id;
    unsigned m=wanted.mute;
    assert(!population_companion_panic(token));assert(!population_companion_panic(0));
    assert(wr==w&&rd==r&&wanted.version==v&&wanted.serial==s&&wanted.cutoff==c&&slot==p&&overflow==o&&event_id==e&&wanted.mute==m);
}
int main(int argc,char **argv){
    assert(argc==3);uint32_t seed=(uint32_t)strtoull(argv[1],0,10);int inject=atoi(argv[2]);
#ifdef POP_HERALD
    sh_init(&context);
#endif
    rd=wr=event_id=seed;wanted.serial=seen_serial=applied_serial=seed;wanted.cutoff=seed;publish();
    assert(!render());uint32_t old=population_companion_begin();assert(old&&population_companion_end(old));
    uint32_t live=population_companion_begin();assert(live&&live!=old);
    trigger(57);assert(render());PopAppliedReceipt r=receipt();
    assert(r.event_valid&&r.event_id==seed+1u&&r.event_origin==0&&r.active);
    uint32_t history=r.event_id;stale(old,inject);assert(render());
    assert(remote(live,1)==POP_QUEUED);
#ifdef POP_HERALD
    source=2;
#endif
    trigger(61);assert(remote(live,2)==POP_QUEUED);assert(remote(live,3)==POP_QUEUED);assert(wr-rd==CAP);
    stale(old,inject);assert(population_companion_panic(live));assert(population_companion_panic(live));
    assert(receipt().event_id==history&&receipt().panic_serial==seed);
    assert(remote(live,4)==POP_BUSY);assert(!render());r=receipt();
    assert(r.muted&&!r.active&&!r.pending&&r.event_id==history&&r.panic_serial==seed+2u&&rd==wr);
#ifdef POP_HERALD
    assert(canonical_receipts[1].event.revision==3);
#endif
    assert(remote(live,4)==POP_QUEUED);assert(render());assert(receipt().active_origin==live);
    assert(remote(live,5)==POP_QUEUED);assert(population_companion_panic(live));
    assert(remote(live,6)==POP_QUEUED);uint32_t fresh=event_id;
    assert(render());r=receipt();assert(r.event_valid&&r.event_id==fresh&&r.active_origin==live&&r.panic_serial==seed+3u);
    assert(remote(live,7)==POP_QUEUED);assert(population_companion_panic(live));
    assert(population_companion_end(live));uint32_t again=population_companion_begin();assert(again!=live&&again);
    stale(live,inject);assert(remote(again,8)==POP_QUEUED);fresh=event_id;
    assert(render());r=receipt();assert(r.event_id==fresh&&r.active_origin==again&&r.panic_serial==seed+4u);
    assert(population_companion_end(again));stale(again,inject);assert(!render());r=receipt();
    assert(!r.active&&!r.pending&&r.event_id==fresh&&!r.active_origin&&r.companion_epoch==0);
    printf("%016llx\n",(unsigned long long)digest);return 0;
}
