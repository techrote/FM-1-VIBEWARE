/* Actual population core + local semantic admission; no transport or ISR claim. */
#include "../platform/companion/population_endpoint.h"
#include "../platform/companion/population_receipt.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct { unsigned count,refuse; vf_plan plan; CvControls c; ShEvent e; uint8_t note; } Sink;
static int queue(void *opaque,const vf_plan *p,CvControls c,uint8_t n,ShEvent e){
    Sink *s=opaque;if(s->refuse)return 0;
    s->count++;s->plan=*p;s->c=c;s->e=e;s->note=n;return 1;
}
static uint64_t render(Sink *s){
    Chimera engine;cv_init(&engine,1234u);
    assert(cv_controls(&engine,s->c));assert(cv_start(&engine,&s->plan));
    unsigned count=0,nonzero=0;uint64_t hash=1469598103934665603ull;
    while(cv_busy(&engine)){
        assert(count++<VF_RATE*400u);int16_t v=cv_next(&engine);
        nonzero+=(v!=0);hash^=(uint16_t)v;hash*=1099511628211ull;
    }
    assert(nonzero>64);cv_panic(&engine);
    for(unsigned i=0;i<VF_RATE/2u;i++)assert(cv_next(&engine)==0);
    return hash;
}
static void scalar_parity(void){
    for(unsigned id=0;id<=POP_PITCH;id++){
        unsigned previous=0;
        for(unsigned v=0;v<128;v++){
            unsigned out=UINT32_MAX;
            assert(pop_chimera_midi7_value(id,v,&out));
            unsigned expected=id==POP_RATE?50u+v*150u/127u:id==POP_PITCH?36u+v*48u/127u:v*2u;
            assert(out==expected&&(!v||out>=previous));previous=out;
            CvControls c={57,100,128,128,0,180,0};
            assert(pop_chimera_parameter(&c,id,out));
        }
        for(unsigned v=128;v<=1024;v++){
            unsigned out=0xdead;
            assert(!pop_chimera_midi7_value(id,v,&out)&&out==0xdead);
        }
        unsigned out=0xdead;
        assert(!pop_chimera_midi7_value(id,UINT32_MAX,&out)&&out==0xdead);
    }
    for(unsigned id=7;id<256;id++)for(unsigned v=0;v<128;v++){
        unsigned out=0xdead;
        assert(!pop_chimera_midi7_value(id,v,&out)&&out==0xdead);
    }
    assert(!pop_chimera_midi7_value(POP_RATE,64,0));
}
static void wire_payloads(void){
    unsigned accepted=0,rejected=0;
    for(unsigned a=0;a<128;a++)for(unsigned b=0;b<128;b++)for(unsigned c=0;c<128;c++){
        uint8_t p[3]={(uint8_t)a,(uint8_t)b,(uint8_t)c},roundtrip[3];uint16_t v=0xdead;
        if(c>3){assert(!pop_wire_get16(p,&v)&&v==0xdead);rejected++;}
        else {assert(pop_wire_get16(p,&v));pop_wire_put16(roundtrip,v);assert(!memcmp(p,roundtrip,3));accepted++;}
    }
    assert(accepted==65536u&&rejected==2031616u);
    ShEvent event={SH_VERSION,3,SH_ACK,3,2,65535,16384},decoded={0};
    ShPolicy policy={0};uint8_t note=0,p[POP_DEFAULT_BYTES]={0};
    assert(pop_wire_event_encode(p,POP_EVENT_BYTES,&event));
    p[11]=SH_ABSTRACT;p[12]=84;p[13]=72;p[14]=1;p[15]=36;
    assert(pop_wire_default_decode(p,sizeof p,&decoded,&policy,&note));
    assert(decoded.revision==65535&&decoded.reference==16384&&decoded.source==3&&decoded.kind==SH_ACK);
    assert(policy.style==SH_ABSTRACT&&policy.pitch==84&&policy.rate==200&&!policy.rule&&!policy.phonemes&&note==36);
    for(unsigned i=0;i<sizeof p;i++){
        uint8_t saved=p[i];p[i]=255;note=99;decoded.revision=7;policy.rate=51;
        assert(!pop_wire_default_decode(p,sizeof p,&decoded,&policy,&note));
        assert(note==99&&decoded.revision==7&&policy.rate==51);p[i]=saved;
    }
    for(size_t n=0;n<=sizeof p+1;n++)if(n!=sizeof p)assert(!pop_wire_default_decode(p,n,&decoded,&policy,&note));
    p[10]=4;assert(!pop_wire_default_decode(p,sizeof p,&decoded,&policy,&note));p[10]=1;
    assert(pop_wire_canonical_encode(p,POP_CANONICAL_BYTES,&event,1));
    assert(p[11]==1&&pop_wire_event_decode(p,POP_EVENT_BYTES,&decoded)&&decoded.revision==65535);
    assert(!pop_wire_canonical_encode(p,POP_CANONICAL_BYTES,&event,2)&&p[11]==1);
    event.reference=65535;assert(!pop_wire_event_encode(p,POP_EVENT_BYTES,&event));
    printf("HERALD_PAYLOAD_PASS canonical=%u rejected=%u\n",accepted,rejected);
}
int main(void){
    wire_payloads();
    scalar_parity();
    Sink s={0};CvControls c={57,100,128,128,0,180,0};
    vf_plan p;assert(vf_plan_text(&p,"the voice changes shape")==0);
    assert(pop_chimera_parameter(&c,POP_RATE,50));
    assert(!pop_chimera_parameter(&c,POP_RATE,49)&&c.rate==50);
    assert(pop_chimera_parameter(&c,POP_RATE,200));
    assert(!pop_chimera_parameter(&c,POP_RATE,201)&&c.rate==200);
    assert(pop_chimera_parameter(&c,POP_RATE,100));
    assert(pop_chimera_parameter(&c,POP_PITCH,36));
    assert(!pop_chimera_parameter(&c,POP_PITCH,35)&&c.pitch==36);
    assert(pop_chimera_parameter(&c,POP_PITCH,84));
    assert(!pop_chimera_parameter(&c,POP_PITCH,85)&&c.pitch==84);
    assert(!pop_chimera_parameter(&c,99,0));
    assert(!pop_chimera_parameter(&c,POP_IDENTITY,256)&&c.identity==128);
    assert(pop_chimera_parameter(&c,POP_PITCH,57));
    assert(pop_chimera_parameter(&c,POP_IDENTITY,0));
    assert(pop_chimera_submit(&p,c,57,0,queue,&s)==POP_BUSY&&s.count==0);
    assert(pop_chimera_submit(&p,c,57,1,queue,&s)==POP_QUEUED&&s.count==1);
    uint64_t a=render(&s);assert(pop_chimera_parameter(&c,POP_IDENTITY,255));
    assert(pop_chimera_submit(&p,c,57,1,queue,&s)==POP_QUEUED);
    uint64_t b=render(&s);assert(a!=b);
    ShContext h;sh_init(&h);ShPolicy policy={SH_ABSTRACT,57,100,0,0};
    ShEvent e={SH_VERSION,0,SH_SIGNAL,2,1,16383,0};
    assert(pop_herald_submit(&h,&e,&policy,57,0,queue,&s)==POP_BUSY&&!h.seen[0]);
    s.refuse=1;assert(pop_herald_submit(&h,&e,&policy,57,1,queue,&s)==POP_BUSY&&!h.seen[0]);
    s.refuse=0;assert(pop_herald_submit(&h,&e,&policy,57,1,queue,&s)==POP_QUEUED);
    assert(h.last[0].revision==16383&&s.e.revision==16383);
    PopCanonicalReceipt canonical={0};PopAppliedReceipt observation={0};
    assert(!pop_canonical_read(&h,SH_SOURCES,&canonical));
    assert(!pop_canonical_read(&h,1,&canonical));
    assert(pop_canonical_read(&h,0,&canonical)&&canonical.active&&canonical.event.revision==16383);
    assert(!observation.event_valid); /* admission does not imply audio start */
    uint64_t signal=render(&s);unsigned queued=s.count;
    pop_receipt_started(&observation,s.e,0,12);
    assert(observation.event_valid&&observation.event_id==0&&observation.event_version==12);
    e.revision=16384;
    assert(pop_herald_submit(&h,&e,&policy,57,0,queue,&s)==POP_BUSY&&h.last[0].revision==16383);
    assert(pop_herald_submit(&h,&e,&policy,57,1,queue,&s)==POP_SUPPRESSED&&h.last[0].revision==16384&&s.count==queued&&s.e.revision==16383);
    assert(pop_canonical_read(&h,0,&canonical)&&canonical.event.revision==16384);
    assert(observation.event.revision==16383&&observation.event.urgency==2&&observation.event.certainty==1);
    e.kind=SH_ACK;e.revision=65535;e.reference=16383;
    assert(pop_herald_submit(&h,&e,&policy,57,1,queue,&s)==POP_REFUSED&&s.count==queued);
    e.reference=16384;
    uint8_t request[POP_DEFAULT_BYTES]={0},wire_note=0;
    assert(pop_wire_event_encode(request,POP_EVENT_BYTES,&e));
    request[11]=SH_ABSTRACT;request[12]=57;request[13]=100;request[15]=57;
    assert(pop_wire_default_decode(request,sizeof request,&e,&policy,&wire_note)&&wire_note==57);
    s.refuse=1;
    assert(pop_herald_submit(&h,&e,&policy,57,1,queue,&s)==POP_BUSY&&h.last[0].revision==16384);
    s.refuse=0;assert(pop_herald_submit(&h,&e,&policy,57,1,queue,&s)==POP_QUEUED);
    assert(s.e.revision==65535&&s.e.reference==16384&&h.last[0].revision==65535);
    assert(pop_canonical_read(&h,0,&canonical)&&canonical.event.revision==65535&&canonical.event.reference==16384);
    assert(observation.event.revision==16383);
    uint64_t ack=render(&s);assert(ack!=signal);
    pop_receipt_started(&observation,s.e,1,13);
    assert(observation.event.revision==65535&&observation.event.reference==16384&&observation.event.kind==SH_ACK);
    assert(pop_herald_submit(&h,&e,&policy,57,1,queue,&s)==POP_REFUSED);
    e.revision=0;assert(pop_herald_submit(&h,&e,&policy,57,1,queue,&s)==POP_REFUSED);
    e.source=1;e.kind=SH_SIGNAL;e.revision=1;e.reference=0;
    assert(pop_herald_submit(&h,&e,&policy,57,1,queue,&s)==POP_QUEUED&&h.last[1].revision==1);
    printf("POPULATION_ENDPOINT_PASS chimera=%016llx/%016llx herald=%016llx/%016llx queued=%u\n",(unsigned long long)a,(unsigned long long)b,(unsigned long long)signal,(unsigned long long)ack,s.count);
    return 0;
}
