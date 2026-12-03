"""Actual adapter native generation/PCM witness; not a USB or ISR timing test."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
DRIVER = r'''
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "population_endpoint.h"
#include "population_receipt.h"
#include "population_wire.h"
#include "population_origin.h"
#include "cyd_endpoint.h"
#include "rate.h"
#define RING_PUBLISH() ((void)0)
static uint32_t fm1_ticks(void){return 0;}
#include "adapter.inc"
static size_t frame_request(CydEndpoint *ep,uint32_t session,uint16_t seq,uint8_t op,
        const uint8_t *payload,size_t n,uint32_t now,uint8_t expected,uint8_t *out){
    uint8_t msg[CYD_ENDPOINT_MAX_FRAME]={0xf0,0x7d,'C','Y',1,0,op};
    assert(n<=48);
    for(unsigned i=0;i<4;i++)msg[7+i]=(uint8_t)((session>>(7u*i))&127u);
    msg[11]=(uint8_t)(seq&127u);msg[12]=(uint8_t)(seq>>7);msg[13]=(uint8_t)n;
    for(size_t i=0;i<n;i++)msg[14+i]=payload[i];
    msg[14+n]=0xf7;size_t got=0;
    assert(cyd_endpoint_receive(ep,msg,15+n,now,out,&got));
    assert(got>=15&&got==15u+out[13]&&out[6]==expected&&out[got-1]==0xf7);
    for(unsigned i=7;i<13;i++)assert(out[i]==msg[i]);
    assert(!ep->reply_pending&&cyd_endpoint_reply(ep,msg)==0);
    return out[13];
}
static unsigned pcm(void){
    unsigned nonzero=0;
    for(unsigned b=0;b<8;b++){
        int32_t out[512]={0};
        app_audio(out,256);
        for(unsigned i=0;i<512;i+=2){assert(out[i]==out[i+1]);nonzero+=out[i]!=0;}
    }
    return nonzero;
}
static PopAppliedReceipt readback(void){
    PopAppliedReceipt r;assert(read_audio_receipt(&r));return r;
}
/* The actual target panel consumes this same audio-owned receipt. */
static void panel_check(PopAppliedReceipt r,unsigned mode,const char *expected){
    char status[16],metrics[16];
    PopPanelAudio v=population_panel_view(&r,overflow);
    population_panel_lines(v,status,metrics);
    assert(v.mode==mode&&v.pitch==r.controls.pitch&&v.rate==r.controls.rate&&v.pending==r.pending);
    assert(v.owner==(mode>=2u?r.owner:0u)&&v.full_seen==(overflow!=0));
    assert(strcmp(status,expected)==0);
    assert(metrics[0]=='P'&&metrics[5]=='R'&&metrics[9]=='%'&&metrics[11]=='Q'&&(unsigned)(metrics[12]-'0')==r.pending&&metrics[13]=='/'&&metrics[14]=='4'&&!metrics[15]);
    assert((unsigned)(metrics[1]-'0')*100u+(unsigned)(metrics[2]-'0')*10u+(unsigned)(metrics[3]-'0')==r.controls.pitch);
    assert((unsigned)(metrics[6]-'0')*100u+(unsigned)(metrics[7]-'0')*10u+(unsigned)(metrics[8]-'0')==r.controls.rate);
    /* History and command revisions alone are not visible state. */
    PopAppliedReceipt changed=r;changed.event_id^=1u;changed.command_version^=256u;
    assert(population_panel_equal(v,population_panel_view(&changed,overflow)));
    changed=r;changed.pending=r.pending==CAP?0u:r.pending+1u;
    assert(!population_panel_equal(v,population_panel_view(&changed,overflow)));
    changed=r;changed.controls.rate=r.controls.rate==200u?50u:200u;
    assert(!population_panel_equal(v,population_panel_view(&changed,overflow)));
    assert(!population_panel_equal(v,population_panel_view(&r,overflow?0u:1u)));
}
static PopAdmission submit_note(uint32_t origin,unsigned revision,unsigned note,int missing){
#ifdef POP_HERALD
    ShEvent e={SH_VERSION,1,SH_CONFLICT,2,1,(uint16_t)revision,0};
    ShPolicy p={SH_ABSTRACT,60,100,0,0};
    return population_companion_submit_herald(origin,missing?0:&e,&p,note);
#else
    (void)revision;
    vf_plan p;assert(vf_plan_phonemes(&p,"AA1 IY2 UW1")==0);
    CvControls c=wanted.controls;c.pitch=60;
    return population_companion_submit_chimera(origin,missing?0:&p,c,note);
#endif
}
static PopAdmission submit(uint32_t origin,unsigned revision){return submit_note(origin,revision,60,0);}
static void rejected_ingress(uint32_t token,unsigned revision){
    const uint32_t w=wr,v=wanted.version,id=event_id,o=overflow,s=slot;
#ifdef POP_HERALD
    const unsigned seen=context.seen[1],prev=context.last[1].revision;
    ShEvent e={SH_VERSION,1,SH_CONFLICT,2,1,(uint16_t)revision,0};
    assert(population_companion_submit_herald(token,&e,0,60)==POP_REFUSED);
    ShPolicy p={SH_ABSTRACT,60,100,0,0};
    ShEvent invalid=e;
    invalid.version=0;
    assert(population_companion_submit_herald(token,&invalid,&p,60)==POP_REFUSED);
    invalid=e;invalid.source=SH_SOURCES;
    assert(population_companion_submit_herald(token,&invalid,&p,60)==POP_REFUSED);
    invalid=e;invalid.kind=SH_KIND_COUNT;
    assert(population_companion_submit_herald(token,&invalid,&p,60)==POP_REFUSED);
    invalid=e;invalid.urgency=4;
    assert(population_companion_submit_herald(token,&invalid,&p,60)==POP_REFUSED);
    invalid=e;invalid.certainty=4;
    assert(population_companion_submit_herald(token,&invalid,&p,60)==POP_REFUSED);
    invalid=e;invalid.revision=0;
    assert(population_companion_submit_herald(token,&invalid,&p,60)==POP_REFUSED);
    invalid=e;invalid.reference=1;
    assert(population_companion_submit_herald(token,&invalid,&p,60)==POP_REFUSED);
    invalid=e;invalid.kind=SH_ACK;
    assert(population_companion_submit_herald(token,&invalid,&p,60)==POP_REFUSED);
    invalid.reference=invalid.revision;
    assert(population_companion_submit_herald(token,&invalid,&p,60)==POP_REFUSED);
    assert(population_companion_submit_policy(token,&invalid,SH_ABSTRACT,60,100,60,POP_HERALD_DEFAULT,0,0)==POP_REFUSED);
    p.style=SH_STYLE_COUNT;
    assert(population_companion_submit_herald(token,&e,&p,60)==POP_REFUSED);
    p.style=SH_ABSTRACT;p.pitch=35;
    assert(population_companion_submit_herald(token,&e,&p,60)==POP_REFUSED);
    p.pitch=60;p.rate=201;
    assert(population_companion_submit_herald(token,&e,&p,60)==POP_REFUSED);
#else
    vf_plan p;assert(vf_plan_phonemes(&p,"AA1 IY2 UW1")==0);
    CvControls controls=wanted.controls;controls.pitch=35;
    assert(population_companion_submit_chimera(token,&p,controls,60)==POP_REFUSED);
    controls.pitch=60;controls.rate=201;
    assert(population_companion_submit_chimera(token,&p,controls,60)==POP_REFUSED);
    controls.rate=100;
    vf_plan invalid=p;invalid.truncated=1;
    assert(population_companion_submit_chimera(token,&invalid,controls,60)==POP_REFUSED);
    invalid=p;invalid.count=0;
    assert(population_companion_submit_chimera(token,&invalid,controls,60)==POP_REFUSED);
    invalid=p;invalid.count=VF_MAX_SEGMENTS+1u;
    assert(population_companion_submit_chimera(token,&invalid,controls,60)==POP_REFUSED);
    invalid=p;invalid.segments[0].phoneme=VF_PH_COUNT;
    assert(population_companion_submit_chimera(token,&invalid,controls,60)==POP_REFUSED);
    invalid=p;invalid.segments[0].duration_ms=0;
    assert(population_companion_submit_chimera(token,&invalid,controls,60)==POP_REFUSED);
#endif
    assert(submit(0,revision)==POP_REFUSED);
    assert(submit_note(token,revision,35,0)==POP_REFUSED);
    assert(submit_note(token,revision,85,0)==POP_REFUSED);
    assert(submit_note(token,revision,316,0)==POP_REFUSED);
    assert(submit_note(token,revision,UINT32_MAX,0)==POP_REFUSED);
    assert(submit_note(token,revision,60,1)==POP_REFUSED);
    assert(wr==w&&wanted.version==v&&event_id==id&&overflow==o&&slot==s);
#ifdef POP_HERALD
    assert(context.seen[1]==seen&&context.last[1].revision==prev);
#endif
}
int main(void){
#ifdef POP_HERALD
    sh_init(&context);
#else
    for(unsigned i=0;i<4u;i++){
        const char *first=population_panel_bank_line(i,0),*second=population_panel_bank_line(i,1);
        char joined[64];assert(strlen(first)<=28u&&strlen(second)<=28u);
        assert(snprintf(joined,sizeof joined,"%s%s%s",first,*second?" ":"",second)>0);
        assert(!strcmp(joined,banks[i]));assert((*second!=0)==(i==1u));
    }
    assert(!strcmp(banks[1],"M AE1 SH IY2 N SIL V OW1 K AH L"));
    assert(!*population_panel_bank_line(4,0)&&!*population_panel_bank_line(1,2));
    puts("CHIMERA_BANK_LINES_PASS");
#endif
    assert(pcm()==0);
    rejected_ingress(0,16384);
    wanted.controls.identity=200;wanted.version++;publish();
    assert(pcm()==0);
    PopAppliedReceipt r=readback();
    assert(r.controls.identity==200&&r.muted&&r.command_version==wanted.version);
    panel_check(r,0,"AUDIO MUTED");
    trigger(57);assert(pcm()>0);r=readback();
    assert(r.event_id==1&&r.event_origin==0&&r.active_origin==0&&r.active);
    panel_check(r,2,"FM1 NOTE 057");
    uint32_t a=population_companion_begin();assert(a&& !population_companion_begin());
    rejected_ingress(a,16384);
    assert(submit(a,16384)==POP_QUEUED);
    assert(population_companion_end(a)&&!population_companion_end(a));
    assert(submit(a,16385)==POP_REFUSED);
    rejected_ingress(a,16385);
    assert(pcm()>0);r=readback();
    assert(r.event_id==1&&r.active&&r.active_origin==0&&r.pending==0);
#ifdef POP_HERALD
    assert(canonical_receipts[1].event.revision==16384);
#endif
    uint32_t b=population_companion_begin();assert(b!=a&&b);
    assert(!population_companion_end(a));
    assert(submit(b,16385)==POP_QUEUED);
    assert(pcm()>0);r=readback();
    assert(r.event_id==3&&r.event_origin==b&&r.active_origin==b);
    panel_check(r,3,"EXT NOTE 060");
    assert(submit(b,16386)==POP_QUEUED);
    assert(population_companion_end(b));
    uint32_t c=population_companion_begin();assert(c!=b&&c);
    assert(submit(c,16387)==POP_QUEUED);
    assert(pcm()>0);r=readback();
    assert(r.event_id==5&&r.active_origin==c&&r.event_origin==c&&r.pending==0);
#ifdef POP_HERALD
    assert(r.event.revision==16387);
#endif
    assert(population_companion_end(c));
    assert(pcm()==0);r=readback();
    assert(!r.active&&!r.owner&&!r.active_origin&&r.event_id==5&&r.event_origin==c);
    panel_check(r,1,"AUDIO IDLE");
    uint32_t d=population_companion_begin();
    for(unsigned i=0;i<CAP;i++)assert(submit(d,16388+i)==POP_QUEUED);
    rejected_ingress(d,16400);
    assert(population_companion_end(d));
    uint32_t e=population_companion_begin();
    assert(submit(e,16400)==POP_BUSY);
    assert(pcm()==0);r=readback();assert(r.pending==0&&r.event_id==5);
    assert(submit(e,16400)==POP_QUEUED);
#ifdef POP_HERALD
    source=2; /* distinct local context; avoid duplicate SIGNAL suppression */
#endif
    trigger(61);
    assert(population_companion_end(e));
    assert(pcm()>0);r=readback();assert(r.event_origin==0&&r.active&&r.pending==0);
    panic_now();assert(pcm()==0);r=readback();assert(r.muted&&!r.active);
    /* Typed parameter admission is separate from note admission, including
     * when the FIFO is full. No stale/zero token can change command state. */
    uint32_t f=population_companion_begin();assert(f);
    assert(pcm()==0);r=readback();
    /* Native selector + 7-bit conversion shares admission, not wire IDs. */
    uint32_t scalar_version=wanted.version, scalar_wr=wr, scalar_slot=slot;
    assert(!population_companion_parameter7(0,POP_IDENTITY,127));
    assert(!population_companion_parameter7(e,POP_IDENTITY,127));
    assert(!population_companion_parameter7(f,POP_IDENTITY,128));
    assert(!population_companion_parameter7(f,999,64));
    assert(wanted.version==scalar_version&&wr==scalar_wr&&slot==scalar_slot);
    assert(population_companion_parameter7(f,POP_IDENTITY,127));
    assert(wanted.controls.identity==254&&wanted.version==scalar_version+1&&wr==scalar_wr);
    assert(pcm()==0);r=readback();
    assert(r.controls.identity==254&&r.muted);
    /* Native endpoint still accepts exact 255, not a projected 7-bit echo. */
    assert(population_companion_parameter(f,POP_IDENTITY,255));
    assert(pcm()==0);r=readback();assert(r.controls.identity==255&&r.muted);
    uint32_t old_version=wanted.version, old_wr=wr;
    unsigned old_slot=slot;
    assert(!population_companion_parameter(0,POP_RATE,150));
    assert(!population_companion_parameter(e,POP_RATE,150));
    assert(!population_companion_parameter(f,POP_RATE,49));
    assert(!population_companion_parameter(f,POP_PITCH,85));
    assert(!population_companion_parameter(f,999,100));
    assert(wanted.version==old_version&&wr==old_wr&&slot==old_slot);
    assert(population_companion_parameter(f,POP_RATE,150));
    assert(wanted.version==old_version+1&&wanted.mute&&wr==old_wr);
    assert(readback().command_version==old_version);
    assert(pcm()==0);r=readback();
    assert(r.controls.rate==150&&r.command_version==wanted.version&&r.muted);
    panel_check(r,0,"AUDIO MUTED");
    for(unsigned i=0;i<CAP;i++)assert(submit(f,16500+i)==POP_QUEUED);
    uint32_t first_version=fifo[rd%CAP].version;
    unsigned first_rate=fifo[rd%CAP].controls.rate;
    old_wr=wr;
    assert(population_companion_parameter(f,POP_RATE,175));
    assert(wr==old_wr&&wr-rd==CAP);
    int32_t first_pcm[512]={0};app_audio(first_pcm,256);
    r=readback();assert(r.event_version==first_version&&r.controls.rate==first_rate&&r.pending==CAP-1);
    panel_check(r,3,"EXT NOTE 060");
    assert(pcm()>0);r=readback();
    assert(r.controls.rate==175&&r.command_version==wanted.version&&!r.pending);
    assert(population_companion_end(f));assert(pcm()==0);
    old_version=wanted.version;
    assert(!population_companion_parameter(f,POP_RATE,100));
    assert(wanted.version==old_version);
    r=readback();assert(!r.active&&r.controls.rate==175);
    /* Feedback is scoped to the live lease and waits for actual audio
     * observation of that lease; historical event identity is not relabelled. */
    uint32_t historical_id=r.event_id, historical_origin=r.event_origin;
    uint32_t g=population_companion_begin();assert(g&&g!=f);
    PopAppliedReceipt feedback={0};feedback.command_version=UINT32_MAX;
    assert(!population_companion_read_audio(0,&feedback));
    assert(!population_companion_read_audio(f,&feedback));
    assert(!population_companion_read_audio(g,&feedback));
    assert(!population_companion_read_audio(g,0));
    assert(feedback.command_version==UINT32_MAX);
#ifdef POP_HERALD
    PopCanonicalReceipt cr={0};cr.event.revision=65535;
    assert(!population_companion_read_canonical(f,1,&cr));
    assert(!population_companion_read_canonical(0,1,&cr));
    assert(!population_companion_read_canonical(g,SH_SOURCES,&cr));
    assert(!population_companion_read_canonical(g,3,&cr));
    assert(!population_companion_read_canonical(g,1,0));
    assert(cr.event.revision==65535);
    assert(population_companion_read_canonical(g,1,&cr));
    assert(cr.event.revision==16503);
#endif
    assert(pcm()==0);
    assert(population_companion_read_audio(g,&feedback));
    assert(feedback.companion_epoch==g&&feedback.event_id==historical_id);
    assert(feedback.event_origin==historical_origin&&!feedback.active_origin&&!feedback.active);
    assert(feedback.controls.rate==175&&feedback.command_version==wanted.version);
    assert(population_companion_end(g));
    feedback.command_version=UINT32_MAX;
    assert(!population_companion_read_audio(g,&feedback)&&feedback.command_version==UINT32_MAX);
#ifdef POP_HERALD
    cr.event.revision=65535;
    assert(!population_companion_read_canonical(g,1,&cr)&&cr.event.revision==65535);
#endif
    assert(pcm()==0);assert(readback().companion_epoch==0);
    /* Lease-checked panic reuses the real global cutoff. Stale panic cannot
     * silence standalone or current-generation audio. A fresh event after
     * panic but before audio observation survives the old cutoff. */
    uint32_t h=population_companion_begin();assert(h&&h!=g);
    assert(submit(h,16600)==POP_QUEUED);
    assert(pcm()>0);r=readback();
    assert(r.active&&r.active_origin==h);
    uint32_t sounding=r.event_id, serial=wanted.serial;
    assert(submit(h,16601)==POP_QUEUED);
#ifdef POP_HERALD
    source=3; /* unused standalone source */
#endif
    trigger(61);
    assert(wr-rd==2);
    uint32_t saved_wr=wr,saved_rd=rd,saved_version=wanted.version,saved_slot=slot,saved_cutoff=wanted.cutoff;
    assert(!population_companion_panic(0));
    assert(!population_companion_panic(g));
    assert(wr==saved_wr&&rd==saved_rd&&wanted.version==saved_version&&slot==saved_slot);
    assert(wanted.cutoff==saved_cutoff&&wanted.serial==serial&&!wanted.mute);
    assert(population_companion_panic(h));
    assert(companion_origin.live==h&&wanted.serial==serial+1&&wanted.cutoff==saved_wr&&wanted.mute);
    assert(readback().event_id==sounding&&readback().panic_serial==serial);
    assert(pcm()==0);r=readback();
    assert(r.muted&&!r.active&&!r.pending&&r.event_id==sounding&&r.panic_serial==serial+1);
    assert(r.companion_epoch==h&&r.event_origin==h&&!r.active_origin);
#ifdef POP_HERALD
    assert(canonical_receipts[1].event.revision==16601);
    assert(canonical_receipts[3].event.revision==1);
#endif
    assert(submit(h,16602)==POP_QUEUED);
    assert(pcm()>0);r=readback();assert(r.active&&r.active_origin==h);
    assert(submit(h,16603)==POP_QUEUED);
    assert(population_companion_panic(h));
    assert(submit(h,16604)==POP_QUEUED);
    uint32_t fresh=event_id;
    assert(pcm()>0);r=readback();
    assert(r.event_id==fresh&&r.active_origin==h&&!r.pending&&!r.muted&&r.panic_serial==serial+2);
    assert(population_companion_end(h));
    assert(!population_companion_panic(h));
    assert(pcm()==0);
#ifndef POP_HERALD
    /* Real text and phoneme planners behind length-delimited ingress; no
     * implicit terminator reads, no partial commit and no invalid FIFO debt. */
    uint32_t text_token=population_companion_begin();assert(text_token);
    const char word[]={'v','o','i','c','e'};
    const char phones[]={'A','A','1'};
    const char embedded[]={'A',0,'A'};
    const char nonascii[]={(char)255};
    const char invalid[]={'#'};
    const char invalid_phone[]={'Z','Z','Z'};
    const char blank[]={' '};
    char maximum[VF_TEXT_MAX];
    for(unsigned i=0;i<VF_TEXT_MAX;i++)maximum[i]=i<sizeof word?word[i]:' ';
    saved_wr=wr;saved_version=wanted.version;saved_slot=slot;
    unsigned saved_overflow=overflow;
    assert(population_companion_submit_text(0,POP_TEXT_ASCII,word,sizeof word,60)==POP_REFUSED);
    assert(population_companion_submit_text(h,POP_TEXT_ASCII,word,sizeof word,60)==POP_REFUSED);
    assert(population_companion_submit_text(text_token,99,word,sizeof word,60)==POP_REFUSED);
    assert(population_companion_submit_text(text_token,POP_TEXT_ASCII,word,sizeof word,316)==POP_REFUSED);
    assert(population_companion_submit_text(text_token,POP_TEXT_ASCII,word,VF_TEXT_MAX+1u,60)==POP_REFUSED);
    assert(population_companion_submit_text(text_token,POP_TEXT_ASCII,word,0,60)==POP_REFUSED);
    assert(population_companion_submit_text(text_token,POP_TEXT_ASCII,0,sizeof word,60)==POP_REFUSED);
    assert(population_companion_submit_text(text_token,POP_TEXT_PHONEMES,embedded,sizeof embedded,60)==POP_REFUSED);
    assert(population_companion_submit_text(text_token,POP_TEXT_ASCII,nonascii,sizeof nonascii,60)==POP_REFUSED);
    assert(population_companion_submit_text(text_token,POP_TEXT_ASCII,invalid,sizeof invalid,60)==POP_REFUSED);
    assert(population_companion_submit_text(text_token,POP_TEXT_PHONEMES,invalid_phone,sizeof invalid_phone,60)==POP_REFUSED);
    assert(population_companion_submit_text(text_token,POP_TEXT_ASCII,blank,sizeof blank,60)==POP_REFUSED);
    assert(wr==saved_wr&&wanted.version==saved_version&&slot==saved_slot&&overflow==saved_overflow);
    assert(population_companion_parameter(text_token,POP_RATE,125));
    assert(population_companion_parameter(text_token,POP_IDENTITY,210));
    assert(population_companion_submit_text(text_token,POP_TEXT_ASCII,maximum,sizeof maximum,64)==POP_QUEUED);
    vf_plan expected;assert(vf_plan_text(&expected,"voice")==0);
    Event *q=&fifo[rd%CAP];
    assert(q->plan.count==expected.count&&q->controls.pitch==64&&q->note==64&&q->origin==text_token);
    for(unsigned i=0;i<expected.count;i++){
        const vf_segment *a=&q->plan.segments[i],*b=&expected.segments[i];
        assert(a->phoneme==b->phoneme&&a->stress==b->stress&&a->pitch_semitones==b->pitch_semitones&&a->duration_ms==b->duration_ms);
    }
    assert(pcm()>0);r=readback();
    assert(r.active_origin==text_token&&r.owner==64&&r.controls.pitch==64&&r.controls.rate==125&&r.controls.identity==210);
    for(unsigned i=0;i<CAP;i++)assert(population_companion_submit_text(text_token,POP_TEXT_PHONEMES,phones,sizeof phones,65+i)==POP_QUEUED);
    saved_wr=wr;saved_version=wanted.version;saved_slot=slot;saved_overflow=overflow;
    assert(population_companion_submit_text(text_token,POP_TEXT_ASCII,invalid,sizeof invalid,60)==POP_REFUSED);
    assert(wr==saved_wr&&wanted.version==saved_version&&slot==saved_slot&&overflow==saved_overflow);
    assert(population_companion_submit_text(text_token,POP_TEXT_PHONEMES,phones,sizeof phones,60)==POP_BUSY);
    assert(wr==saved_wr&&wanted.version==saved_version&&slot==saved_slot&&overflow==saved_overflow+1u);
    assert(pcm()>0);r=readback();
    assert(!r.pending&&r.owner==68&&r.active_origin==text_token);
    assert(population_companion_end(text_token));assert(pcm()==0);
    puts("CHIMERA_LENGTH_TEXT_PASS");
    /* Stage the existing speech chunk semantics without allocating wire IDs. */
    uint32_t staged_token=population_companion_begin();assert(staged_token);
    saved_wr=wr;saved_version=wanted.version;saved_slot=slot;saved_overflow=overflow;
    for(size_t at=0;at<sizeof maximum;){
        size_t count=sizeof maximum-at>43u?43u:sizeof maximum-at;
        assert(population_companion_text_chunk(staged_token,POP_TEXT_ASCII,at,maximum+at,count));
        at+=count;
    }
    assert(staged_length==sizeof maximum);
    assert(!population_companion_text_chunk(staged_token,POP_TEXT_ASCII,SIZE_MAX,word,1));
    assert(!population_companion_text_chunk(staged_token,POP_TEXT_ASCII,0,maximum,44));
    assert(!population_companion_text_chunk(staged_token,POP_TEXT_ASCII,0,embedded,sizeof embedded));
    assert(staged_length==sizeof maximum&&staged_mode==POP_TEXT_ASCII);
    assert(population_companion_text_commit(staged_token,POP_TEXT_PHONEMES,sizeof maximum,60)==POP_REFUSED);
    assert(population_companion_text_commit(staged_token,POP_TEXT_ASCII,sizeof maximum-1u,60)==POP_REFUSED);
    assert(wr==saved_wr&&wanted.version==saved_version&&slot==saved_slot&&overflow==saved_overflow);
    assert(population_companion_text_commit(staged_token,POP_TEXT_ASCII,sizeof maximum,66)==POP_QUEUED);
    assert(!staged_length&&population_companion_text_commit(staged_token,POP_TEXT_ASCII,sizeof maximum,66)==POP_REFUSED);
    assert(pcm()>0);r=readback();assert(r.owner==66&&r.active_origin==staged_token);
    char partial[]={'A','A'};
    assert(population_companion_text_chunk(staged_token,POP_TEXT_PHONEMES,0,partial,sizeof partial));
    partial[0]='Z';
    assert(!population_companion_text_chunk(staged_token,POP_TEXT_ASCII,2,"1",1));
    assert(!population_companion_text_chunk(staged_token,POP_TEXT_PHONEMES,3,"1",1));
    assert(!population_companion_text_chunk(text_token,POP_TEXT_PHONEMES,2,"1",1));
    assert(population_companion_text_chunk(staged_token,POP_TEXT_PHONEMES,2,"1",1));
    for(unsigned i=0;i<CAP;i++)assert(population_companion_submit_text(staged_token,POP_TEXT_PHONEMES,phones,sizeof phones,60+i)==POP_QUEUED);
    saved_wr=wr;saved_version=wanted.version;saved_overflow=overflow;
    assert(population_companion_text_commit(staged_token,POP_TEXT_PHONEMES,3,316)==POP_REFUSED);
    assert(overflow==saved_overflow&&staged_length==3&&wr==saved_wr&&wanted.version==saved_version);
    /* A note-less commit takes desired pitch on each attempt, not staging
     * time or the last audio-owned pitch. BUSY cannot latch an old note. */
    assert(wanted.controls.pitch==63);
    assert(population_companion_text_commit_current(staged_token,POP_TEXT_PHONEMES,3)==POP_BUSY);
    assert(overflow==saved_overflow+1u&&staged_length==3&&wr==saved_wr&&wanted.version==saved_version);
    assert(pcm()>0);
    assert(population_companion_parameter(staged_token,POP_PITCH,67));
    saved_wr=wr;saved_version=wanted.version;saved_overflow=overflow;
    assert(population_companion_text_commit_current(text_token,POP_TEXT_PHONEMES,3)==POP_REFUSED);
    assert(population_companion_text_commit_current(staged_token,POP_TEXT_ASCII,3)==POP_REFUSED);
    assert(population_companion_text_commit_current(staged_token,POP_TEXT_PHONEMES,2)==POP_REFUSED);
    assert(staged_length==3&&wr==saved_wr&&wanted.version==saved_version&&overflow==saved_overflow);
    assert(population_companion_text_commit_current(staged_token,POP_TEXT_PHONEMES,3)==POP_QUEUED);
    assert(fifo[rd%CAP].note==67&&fifo[rd%CAP].controls.pitch==67);
    assert(!staged_length&&population_companion_text_commit_current(staged_token,POP_TEXT_PHONEMES,3)==POP_REFUSED);
    assert(pcm()>0);r=readback();assert(r.owner==67&&r.controls.pitch==67&&r.active_origin==staged_token);
    assert(population_companion_text_chunk(staged_token,POP_TEXT_PHONEMES,0,phones,sizeof phones));
    assert(!population_companion_panic(text_token)&&staged_length==sizeof phones);
    assert(population_companion_panic(staged_token)&&!staged_length&&pcm()==0);
    assert(population_companion_text_chunk(staged_token,POP_TEXT_PHONEMES,0,phones,sizeof phones));
    panic_now();assert(!staged_length&&pcm()==0);
    assert(population_companion_text_chunk(staged_token,POP_TEXT_PHONEMES,0,phones,sizeof phones));
    assert(population_companion_end(staged_token)&&!staged_length);
    uint32_t next_token=population_companion_begin();assert(next_token);
    assert(population_companion_text_commit(next_token,POP_TEXT_PHONEMES,3,60)==POP_REFUSED);
    assert(population_companion_text_commit_current(next_token,POP_TEXT_PHONEMES,3)==POP_REFUSED);
    assert(!population_companion_text_chunk(staged_token,POP_TEXT_PHONEMES,0,phones,sizeof phones));
    assert(!population_companion_text_chunk(next_token,POP_TEXT_PHONEMES,2,"1",1));
    assert(population_companion_end(next_token)&&pcm()==0);
    puts("CHIMERA_STAGED_TEXT_PASS");
#else
    /* Real bounded policy ingress, including the parser and actual target
     * adapter. Source 1 has prior canonical state from the origin witness. */
    uint32_t policy_token=population_companion_begin();assert(policy_token);
    ShEvent pe={SH_VERSION,1,SH_CONFLICT,2,1,16700,0};
    const char rule[]={'$','s',' ','$','e'};
    const char badrule[]={'$','q'};
    const char dollar[]={'$'};
    const char embedded_policy[]={'A',0,'A'};
    const char badphone[]={'Z','Z','Z'};
    char maxrule[SH_RULE_MAX-1u],maxphone[VF_TEXT_MAX];
    for(unsigned i=0;i<sizeof maxrule;i++)maxrule[i]=i<sizeof rule?rule[i]:' ';
    for(unsigned i=0;i<sizeof maxphone;i++)maxphone[i]=i==0?'A':i==1?'A':i==2?'1':' ';
    saved_wr=wr;saved_version=wanted.version;saved_slot=slot;
    unsigned saved_overflow=overflow;
    uint16_t prior_revision=context.last[1].revision;
    assert(population_companion_submit_policy(0,&pe,SH_SPOKEN,62,125,64,POP_HERALD_RULE,rule,sizeof rule)==POP_REFUSED);
    assert(population_companion_submit_policy(h,&pe,SH_SPOKEN,62,125,64,POP_HERALD_RULE,rule,sizeof rule)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,0,SH_SPOKEN,62,125,64,POP_HERALD_RULE,rule,sizeof rule)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,&pe,256,62,125,64,POP_HERALD_DEFAULT,0,0)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,318,125,64,POP_HERALD_DEFAULT,0,0)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,62,381,64,POP_HERALD_DEFAULT,0,0)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,62,125,320,POP_HERALD_DEFAULT,0,0)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,62,125,64,99,0,0)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,62,125,64,POP_HERALD_DEFAULT,rule,sizeof rule)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,&pe,SH_ABSTRACT,62,125,64,POP_HERALD_RULE,rule,sizeof rule)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,62,125,64,POP_HERALD_RULE,maxrule,SH_RULE_MAX)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,62,125,64,POP_HERALD_RULE,0,1)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,62,125,64,POP_HERALD_RULE,badrule,sizeof badrule)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,62,125,64,POP_HERALD_RULE,dollar,sizeof dollar)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,62,125,64,POP_HERALD_RULE,embedded_policy,sizeof embedded_policy)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,62,125,64,POP_HERALD_PHONEMES,badphone,sizeof badphone)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,62,125,64,POP_HERALD_PHONEMES,maxphone,VF_TEXT_MAX+1u)==POP_REFUSED);
    assert(wr==saved_wr&&wanted.version==saved_version&&slot==saved_slot&&overflow==saved_overflow&&context.last[1].revision==prior_revision);
    ShContext expected_context=context;
    ShPolicy expected_policy={SH_SPOKEN,62,125,"$s $e",0};
    CvControls expected_controls;vf_plan expected_plan;
    assert(sh_plan(&expected_context,&pe,&expected_policy,&expected_plan,&expected_controls)==SH_PLANNED);
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,62,125,64,POP_HERALD_RULE,maxrule,sizeof maxrule)==POP_QUEUED);
    Event *pq=&fifo[rd%CAP];
    assert(pq->plan.count==expected_plan.count&&pq->controls.pitch==62&&pq->controls.rate==125&&pq->note==64&&pq->origin==policy_token);
    for(unsigned i=0;i<expected_plan.count;i++){
        const vf_segment *a=&pq->plan.segments[i],*b=&expected_plan.segments[i];
        assert(a->phoneme==b->phoneme&&a->stress==b->stress&&a->pitch_semitones==b->pitch_semitones&&a->duration_ms==b->duration_ms);
    }
    for(unsigned i=0;i<sizeof maxrule;i++)maxrule[i]='?';
    assert(pcm()>0);r=readback();
    assert(r.active_origin==policy_token&&r.owner==64&&r.controls.pitch==62&&r.controls.rate==125&&r.event.revision==16700);
    pe.revision=16701;
    assert(population_companion_submit_policy(policy_token,&pe,SH_SUNG,65,150,65,POP_HERALD_PHONEMES,maxphone,sizeof maxphone)==POP_QUEUED);
    for(unsigned i=0;i<sizeof maxphone;i++)maxphone[i]='?';
    assert(pcm()>0);r=readback();
    assert(r.event.revision==16701&&r.controls.identity==255&&r.controls.pitch==65&&r.owner==65);
    for(unsigned i=0;i<CAP;i++){
        pe.revision=(uint16_t)(16702+i);
        assert(population_companion_submit_policy(policy_token,&pe,SH_ABSTRACT,60,100,60,POP_HERALD_DEFAULT,0,0)==POP_QUEUED);
    }
    saved_wr=wr;saved_version=wanted.version;saved_slot=slot;saved_overflow=overflow;
    prior_revision=context.last[1].revision;pe.revision=16710;
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,60,100,60,POP_HERALD_RULE,badrule,sizeof badrule)==POP_REFUSED);
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,60,100,60,POP_HERALD_PHONEMES,badphone,sizeof badphone)==POP_REFUSED);
    assert(wr==saved_wr&&wanted.version==saved_version&&slot==saved_slot&&overflow==saved_overflow&&context.last[1].revision==prior_revision);
    assert(population_companion_submit_policy(policy_token,&pe,SH_ABSTRACT,60,100,60,POP_HERALD_DEFAULT,0,0)==POP_BUSY);
    assert(overflow==saved_overflow+1u&&wr==saved_wr&&wanted.version==saved_version&&context.last[1].revision==prior_revision);
    assert(pcm()>0);r=readback();assert(!r.pending&&r.event.revision==16705&&r.active_origin==policy_token);
    /* Suppression must not publish a command, and malformed lexical input
     * must not advance canonical context even on a suppressible SIGNAL. */
    pe.kind=SH_SIGNAL;pe.revision=16711;
    assert(population_companion_submit_policy(policy_token,&pe,SH_ABSTRACT,60,100,60,POP_HERALD_DEFAULT,0,0)==POP_QUEUED);
    assert(pcm()>0);saved_wr=wr;saved_version=wanted.version;pe.revision++;
    assert(population_companion_submit_policy(policy_token,&pe,SH_SPOKEN,60,100,60,POP_HERALD_RULE,badrule,sizeof badrule)==POP_REFUSED);
    assert(context.last[1].revision==16711&&wr==saved_wr&&wanted.version==saved_version);
    assert(population_companion_submit_policy(policy_token,&pe,SH_ABSTRACT,60,100,60,POP_HERALD_DEFAULT,0,0)==POP_SUPPRESSED);
    assert(context.last[1].revision==16712&&wr==saved_wr&&wanted.version==saved_version);
    assert(population_companion_end(policy_token));assert(pcm()==0);
    puts("HERALD_LENGTH_POLICY_PASS");
#endif
    /* Candidate payload dispatcher exercises actual app/core, not a second
     * model. Test both selector readiness and immutable historical identity. */
    uint32_t wire_token=population_companion_begin();assert(wire_token);
    uint8_t response[POP_WIRE_MAX]={0},op=0,query=0;
    size_t response_n=0;
    assert(!population_wire_dispatch(wire_token,POP_WIRE_APPLIED_QUERY,&query,1,&op,response,&response_n));
    assert(op==POP_WIRE_APPLIED_REPLY&&response_n==1&&response[0]==0);
    assert(population_wire_dispatch(0,POP_WIRE_PANIC,0,0,&op,response,&response_n)==3);
#ifdef POP_HERALD
    uint8_t payload[POP_DEFAULT_BYTES]={0};
    ShEvent next_event={SH_VERSION,1,SH_CONFLICT,2,1,16713,0};
    assert(pop_wire_event_encode(payload,POP_EVENT_BYTES,&next_event));
    payload[11]=SH_ABSTRACT;payload[12]=84;payload[13]=72;payload[14]=1;payload[15]=36;
    assert(!population_wire_dispatch(wire_token,POP_WIRE_HERALD,payload,sizeof payload,&op,response,&response_n));
    assert(op==POP_WIRE_ADMISSION&&response_n==1&&response[0]==1);
    query=1;
    assert(!population_wire_dispatch(wire_token,POP_WIRE_CANONICAL_QUERY,&query,1,&op,response,&response_n));
    assert(op==POP_WIRE_CANONICAL_REPLY&&response_n==POP_CANONICAL_BYTES&&response[11]==1);
    ShEvent canonical_event;assert(pop_wire_event_decode(response,POP_EVENT_BYTES,&canonical_event)&&canonical_event.revision==16713);
#else
    const uint8_t pitch[]={POP_PITCH,127};
    assert(!population_wire_dispatch(wire_token,POP_WIRE_PARAMETER,pitch,sizeof pitch,&op,response,&response_n));
    assert(op==POP_WIRE_ADMISSION&&response_n==1&&response[0]==3);
    const uint8_t chunk[]={POP_TEXT_PHONEMES,0,0,3,'A','A','1'};
    const uint8_t commit[]={POP_TEXT_PHONEMES,3,0};
    assert(!population_wire_dispatch(wire_token,POP_WIRE_CHUNK,chunk,sizeof chunk,&op,response,&response_n));
    assert(op==POP_WIRE_ADMISSION&&response[0]==3);
    assert(!population_wire_dispatch(wire_token,POP_WIRE_COMMIT,commit,sizeof commit,&op,response,&response_n));
    assert(op==POP_WIRE_ADMISSION&&response[0]==1);
    assert(population_wire_dispatch(wire_token,POP_WIRE_COMMIT,commit,sizeof commit,&op,response,&response_n)==4);
#endif
    assert(pcm()>0);r=readback();query=0;
    assert(!population_wire_dispatch(wire_token,POP_WIRE_APPLIED_QUERY,&query,1,&op,response,&response_n));
    assert(op==POP_WIRE_APPLIED_REPLY&&response_n==POP_WIRE_CURRENT_BYTES&&response[13]==84);
    assert(response[14]==1&&response[15]==r.owner&&response[28]==2);
    assert(response[1]+128u*response[2]==r.controls.identity);
    assert(response[5]+128u*response[6]==r.controls.rate);
    query=1;
    assert(!population_wire_dispatch(wire_token,POP_WIRE_APPLIED_QUERY,&query,1,&op,response,&response_n));
    assert(response_n==POP_WIRE_HISTORY_BYTES&&response[1]==1&&response[23]==2);
#ifdef POP_HERALD
    assert(pop_wire_event_decode(response+2,POP_EVENT_BYTES,&canonical_event)&&canonical_event.revision==16713);
#else
    for(unsigned j=2;j<13;j++)assert(response[j]==0);
#endif
    assert(!population_wire_dispatch(wire_token,POP_WIRE_PANIC,0,0,&op,response,&response_n)&&response[0]==3);
    assert(pcm()==0);
    assert(population_companion_end(wire_token));
    uint32_t fresh_wire=population_companion_begin();assert(fresh_wire);
    assert(population_wire_dispatch(wire_token,POP_WIRE_APPLIED_QUERY,&query,1,&op,response,&response_n)==3);
    assert(!population_wire_dispatch(fresh_wire,POP_WIRE_APPLIED_QUERY,&query,1,&op,response,&response_n)&&response_n==1);
    assert(pcm()==0);
    assert(!population_wire_dispatch(fresh_wire,POP_WIRE_APPLIED_QUERY,&query,1,&op,response,&response_n));
    assert(response_n==POP_WIRE_HISTORY_BYTES&&response[23]==3);
    r=readback();r.event_id=UINT32_MAX;r.event_version=0x80000000u;
    assert(pop_wire_applied_encode(response,1,fresh_wire,&r)==POP_WIRE_HISTORY_BYTES);
    for(unsigned j=13;j<17;j++)assert(response[j]==127);
    assert(response[17]==15&&response[22]==8);
    assert(population_companion_end(fresh_wire)&&pcm()==0);
    puts("POPULATION_TYPED_DISPATCH_PASS");
    CydEndpoint ep;
    PopFrameLease lease={0};
    uint8_t framed[CYD_ENDPOINT_MAX_FRAME],profile_id=POP_CANDIDATE_PROFILE;
    assert(!cyd_endpoint_init_profile(&ep,profile_id,1,0,0,0));
    assert(population_frame_init(&ep,&lease,1));
    assert(frame_request(&ep,42,16382,CYD_DISCOVER,&profile_id,1,10,CYD_IDENTITY,framed)==6);
    uint32_t framed_token=lease.token;assert(framed_token&&lease.session==42);
    assert(framed[14]==profile_id&&framed[15]==1&&framed[16]==0&&framed[19]==1);
    assert((framed[17]+128u*framed[18])==(profile_id==6?386u:768u));
    query=0;
    assert(frame_request(&ep,42,16383,POP_WIRE_APPLIED_QUERY,&query,1,11,POP_WIRE_APPLIED_REPLY,framed)==1);
    assert(frame_request(&ep,43,0,POP_WIRE_PANIC,0,0,12,CYD_ERROR,framed)==1&&framed[14]==3);
#ifdef POP_HERALD
    ShEvent framed_event={SH_VERSION,1,SH_CONFLICT,3,3,65535,0};
    assert(pop_wire_event_encode(payload,POP_EVENT_BYTES,&framed_event));
    assert(frame_request(&ep,42,0,POP_WIRE_HERALD,payload,sizeof payload,13,POP_WIRE_ADMISSION,framed)==1&&framed[14]==1);
#else
    assert(frame_request(&ep,42,0,POP_WIRE_CHUNK,chunk,sizeof chunk,13,POP_WIRE_ADMISSION,framed)==1&&framed[14]==3);
    assert(frame_request(&ep,42,1,POP_WIRE_COMMIT,commit,sizeof commit,14,POP_WIRE_ADMISSION,framed)==1&&framed[14]==1);
#endif
    assert(pcm()>0);
    assert(frame_request(&ep,42,2,POP_WIRE_APPLIED_QUERY,&query,1,16,POP_WIRE_APPLIED_REPLY,framed)==POP_WIRE_CURRENT_BYTES);
    assert(framed[14+28]==2);
    assert(frame_request(&ep,42,2,POP_WIRE_PANIC,0,0,17,CYD_ERROR,framed)==1&&framed[14]==6);
    assert(frame_request(&ep,42,3,CYD_DISCOVER,&profile_id,1,100,CYD_IDENTITY,framed)==6);
    assert(lease.token==framed_token&&ep.last_ms==16&&ep.sequence==2);
    assert(frame_request(&ep,42,3,POP_WIRE_PANIC,0,0,1516,CYD_ERROR,framed)==1&&framed[14]==3);
    assert(!lease.token&&!ep.session&&ep.expired==1&&pcm()==0);
    assert(frame_request(&ep,44,0,CYD_DISCOVER,&profile_id,1,1517,CYD_IDENTITY,framed)==6);
    assert(lease.token!=framed_token&&lease.token);
    query=1;
    assert(frame_request(&ep,44,1,POP_WIRE_APPLIED_QUERY,&query,1,1518,POP_WIRE_APPLIED_REPLY,framed)==1);
    assert(pcm()==0);
    assert(frame_request(&ep,44,2,POP_WIRE_APPLIED_QUERY,&query,1,1519,POP_WIRE_APPLIED_REPLY,framed)==POP_WIRE_HISTORY_BYTES);
    assert(framed[14+23]==3);
    cyd_endpoint_disconnect(&ep);
    assert(!lease.token&&!companion_origin.live&&pcm()==0);
    puts("POPULATION_FRAMED_CANDIDATE_PASS");
    PopOrigin exhausted={UINT32_MAX,0};assert(!pop_origin_begin(&exhausted));
#ifdef POP_HERALD
    /* Actual local PLAY result: suppressing an unchanged SIGNAL after panic
     * advances canonical context, never queues audio or changes history. */
    source=0;kind=SH_SIGNAL;urgency=(context.last[source].urgency+1u)%4u;
    assert(trigger(57)==POP_QUEUED);
    assert(pcm()>0);panic_now();assert(pcm()==0);
    r=readback();
    unsigned revision=context.last[source].revision;
    uint32_t prior_id=r.event_id, prior_version=wanted.version, prior_wr=wr;
    PopAdmission local_result=trigger(57);
    assert(local_result==POP_SUPPRESSED);
    assert(!strcmp(population_panel_play_line(local_result),"PLAY: SUPPRESSED"));
    assert(canonical_receipts[source].event.revision==revision+1u);
    assert(wr==prior_wr&&wanted.version==prior_version&&pcm()==0);
    r=readback();assert(r.event_id==prior_id&&r.muted&&!r.active&&!r.pending);
    panel_check(r,0,"AUDIO MUTED");
    urgency=(urgency+1u)%4u;
    assert(trigger(57)==POP_QUEUED&&pcm()>0);
    assert(readback().event_id==prior_id+1u);
    assert(!strcmp(population_panel_play_line(POP_QUEUED),"PLAY: QUEUED"));
    assert(!strcmp(population_panel_play_line(POP_BUSY),"PLAY: BUSY"));
    assert(!strcmp(population_panel_play_line(POP_REFUSED),"PLAY: REFUSED"));
    assert(!*population_panel_play_line(POP_PLAY_NONE));
    panic_now();assert(pcm()==0);
    puts("HERALD_LOCAL_PLAY_FEEDBACK_PASS");
#endif
    puts("POPULATION_APPLIED_PANEL_PASS");
#ifdef POP_HERALD
    puts("HERALD_ORIGIN_PASS");
#else
    puts("CHIMERA_ORIGIN_PASS");
#endif
}
'''
def main():
    p = argparse.ArgumentParser()
    p.add_argument("--cc", required=True)
    args = p.parse_args()
    data = (ROOT / "instruments/tts_population/fm1_app.h").read_text()
    start = data.index("enum { CAP=4 };")
    end = data.index("static unsigned adjust", start)
    with tempfile.TemporaryDirectory() as tmp:
        d = Path(tmp)
        (d / "adapter.inc").write_text(data[start:end])
        (d / "driver.c").write_text(DRIVER)
        for herald in (False, True):
            exe = d / ("herald" if herald else "chimera")
            subprocess.run([args.cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                            "-Wno-unused-function", "-Wno-unused-variable",
                            "-fsanitize=undefined", "-fno-sanitize-recover=all",
                            "-DPOP_TYPED_FRAME_CANDIDATE", *(["-DPOP_HERALD"] if herald else []),
                            "-I"+str(ROOT/"platform/companion"),
                            "-I"+str(ROOT/"platform/emulator"),
                            str(d/"driver.c"), str(ROOT/"instruments/voxform/voxform.c"),
                            str(ROOT/"instruments/tts_population/population.c"),
                            str(ROOT/"platform/companion/cyd_endpoint.c"), "-o", str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
if __name__ == "__main__":
    main()
