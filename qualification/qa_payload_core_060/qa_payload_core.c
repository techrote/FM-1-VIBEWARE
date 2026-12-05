/* Independent native codec-to-planner/PCM qualification; not a transport test. */
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "platform/companion/population_endpoint.h"

typedef struct { vf_plan plan; CvControls controls; ShEvent event; uint8_t note; unsigned calls; } Capture;
static ShContext wire_context, direct_context;
static uint64_t digest;
static unsigned renders, suppressed, rejected, samples;
static int eq_event(const ShEvent *a,const ShEvent *b){
    return a->version==b->version&&a->source==b->source&&a->kind==b->kind&&a->urgency==b->urgency&&a->certainty==b->certainty&&a->revision==b->revision&&a->reference==b->reference;
}
static int capture(void *o,const vf_plan *plan,CvControls c,uint8_t note,ShEvent e){
    Capture *v=o;v->plan=*plan;v->controls=c;v->event=e;v->note=note;v->calls++;return 1;
}
void qa_reset(void){
    memset(&wire_context,0,sizeof wire_context);memset(&direct_context,0,sizeof direct_context);
    sh_init(&wire_context);sh_init(&direct_context);
}
void qa_init(void){digest=UINT64_C(14695981039346656037);renders=suppressed=rejected=samples=0;qa_reset();}
static void parity(const Capture *v,const vf_plan *p,CvControls c){
    Chimera a,b; cv_init(&a,0x531247u);cv_init(&b,0x531247u);
    assert(cv_controls(&a,v->controls)&&cv_controls(&b,c));
    assert(cv_start(&a,&v->plan)&&cv_start(&b,p));
    unsigned count=0,nonzero=0;
    while(cv_busy(&a)||cv_busy(&b)){
        assert(cv_busy(&a)==cv_busy(&b));
        int16_t x=cv_next(&a),y=cv_next(&b);assert(x==y);nonzero+=(x!=0);
        uint16_t bits=(uint16_t)x;digest=(digest^(bits&255u))*UINT64_C(1099511628211);digest=(digest^(bits>>8))*UINT64_C(1099511628211);
        assert(++count<=VF_RATE*60u);
    }
    assert(count&&nonzero);renders++;samples+=count;
    cv_panic(&a);cv_panic(&b);
    for(unsigned i=0;i<VF_RATE/2u;i++)assert(cv_next(&a)==0&&cv_next(&b)==0);
}
int qa_submit(const uint8_t *data,size_t len,unsigned src,unsigned kind,unsigned urgency,unsigned certainty,unsigned rev,unsigned ref,unsigned style,unsigned pitch,unsigned rate,unsigned owner,uint8_t response[12]){
    ShEvent decoded,expected={1,(uint8_t)src,(uint8_t)kind,(uint8_t)urgency,(uint8_t)certainty,(uint16_t)rev,(uint16_t)ref};
    ShPolicy policy,direct_policy={(uint8_t)style,(uint8_t)pitch,(uint8_t)rate,0,0};uint8_t note;
    assert(pop_wire_default_decode(data,len,&decoded,&policy,&note));
    assert(eq_event(&decoded,&expected)&&policy.style==style&&policy.pitch==pitch&&policy.rate==rate&&note==owner&&!policy.rule&&!policy.phonemes);
    Capture cap={0};unsigned char before[sizeof wire_context];memcpy(before,&wire_context,sizeof before);
    assert(pop_herald_submit(&wire_context,&decoded,&policy,note,0,capture,&cap)==POP_BUSY);
    assert(!memcmp(before,&wire_context,sizeof before)&&cap.calls==0);
    vf_plan plan;CvControls controls;
    int native=sh_plan(&direct_context,&expected,&direct_policy,&plan,&controls);
    PopAdmission got=pop_herald_submit(&wire_context,&decoded,&policy,note,1,capture,&cap);
    assert((native==SH_PLANNED&&got==POP_QUEUED)||(native==SH_SUPPRESSED&&got==POP_SUPPRESSED)||(native==SH_REFUSED&&got==POP_REFUSED));
    if(got==POP_QUEUED){assert(cap.calls==1&&cap.note==owner&&eq_event(&cap.event,&expected));parity(&cap,&plan,controls);}
    else {assert(!cap.calls);if(got==POP_SUPPRESSED)suppressed++;else rejected++;}
    for(unsigned i=0;i<SH_SOURCES;i++)assert(wire_context.active[i]==direct_context.active[i]&&wire_context.seen[i]==direct_context.seen[i]&&eq_event(&wire_context.last[i],&direct_context.last[i]));
    if(got==POP_REFUSED){assert(!memcmp(before,&wire_context,sizeof before));return got;}
    assert(pop_wire_canonical_encode(response,12,&wire_context.last[src],wire_context.active[src]));
    return got;
}
void qa_malformed(const uint8_t *data,size_t len){
    ShEvent e;ShPolicy p;uint8_t note=0xa5;unsigned char eb[sizeof e],pb[sizeof p],ctx[sizeof wire_context];
    memset(&e,0xa5,sizeof e);memset(&p,0xa5,sizeof p);memcpy(eb,&e,sizeof e);memcpy(pb,&p,sizeof p);memcpy(ctx,&wire_context,sizeof ctx);
    assert(!pop_wire_default_decode(data,len,&e,&p,&note));
    assert(!memcmp(eb,&e,sizeof e)&&!memcmp(pb,&p,sizeof p)&&note==0xa5&&!memcmp(ctx,&wire_context,sizeof ctx));
}
void qa_totals(uint64_t *d,unsigned *r,unsigned *s,unsigned *x,unsigned *n){*d=digest;*r=renders;*s=suppressed;*x=rejected;*n=samples;}
