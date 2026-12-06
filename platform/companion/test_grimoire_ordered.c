/* SPDX-License-Identifier: MIT */
#include "grimoire_ordered.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define N 257u
static GrCydEvent panel(unsigned flags,unsigned x,int delta) {
    return (GrCydEvent){GCO_PANEL,0,0,{(uint8_t)flags,(uint8_t)x,(int8_t)delta}};
}
static GrCydEvent remote(unsigned op,unsigned a,unsigned b) {
    return (GrCydEvent){(uint8_t)op,(uint8_t)a,(uint8_t)b,{0}};
}
static void block(GrCydQueue *q,GrCydRuntime *r,int32_t *pcm) {
    memset(pcm,0,2u*N*sizeof *pcm);gr_cyd_boundary(q,r,pcm,N);
}
static void silent(const int32_t *pcm) {for(unsigned i=0;i<2u*N;i++)assert(!pcm[i]);}
/* The historical endpoint remains a comparison oracle for plain CY1
 * commands: all presets, release, panic + fresh note in one boundary. */
static void legacy_compare(void) {
    GrCydQueue q={0};GrCydRuntime r={0};CydOrbitCommand cmd;CydOrbitRuntime legacy={0};VwRate rate={0};
    int32_t pcm[2*N];cyd_orbit_init(&cmd);
    unsigned frames=0;
    for(unsigned p=0;p<3;p++)for(unsigned step=0;step<12;step++) {
        GrCydEvent events[4];unsigned count=0;
        if(step==0){events[count++]=remote(CYD_SET_PRESET,p,0);events[count++]=remote(CYD_SET_PARAMETER,0,63);events[count++]=remote(CYD_SET_PARAMETER,1,107);events[count++]=remote(CYD_NOTE,59,1);}
        if(step==3)events[count++]=remote(CYD_NOTE,36,0);
        if(step==4)events[count++]=remote(CYD_NOTE,59,0);
        if(step==6){events[count++]=remote(CYD_PANIC,0,0);events[count++]=remote(CYD_NOTE,48,127);}
        if(step==9)events[count++]=remote(CYD_PANIC,0,0);
        for(unsigned i=0;i<count;i++) {
            GrCydEvent e=events[i];const uint8_t data[2]={e.a,e.b};
            assert(gr_cyd_submit(&q,e));assert(cyd_orbit_apply(&cmd,e.kind,data));
        }
        if(cyd_orbit_sync(&legacy,&cmd))vw_rate_clear(&rate);
        block(&q,&r,pcm);
        for(unsigned i=0;i<N;i++) {
            int16_t v=cmd.panic?0:vw_rate_step(&rate,cyd_orbit_next,&legacy);
            assert(pcm[2u*i]==v&&pcm[2u*i+1u]==v);frames++;
        }
        assert(r.state.values[0]==cmd.x&&r.state.values[1]==cmd.y&&r.state.note==cmd.note&&r.state.gate==cmd.gate&&r.state.preset==cmd.preset);
    }
    printf("PASS: %u exact historical CY1 stereo frames, three presets, release, coalesced panic and restart\n",frames);
}
/* QA172: a second close before the audio boundary must not move the first
 * LOSS behind a local PLAY. Exercise the real queue, rate cache and Orbit
 * against explicitly ordered LOSS/PLAY/LOSS, not a simulated gate only. */
static void retirement_order(void) {
    for(unsigned preset=0;preset<3;preset++)for(unsigned closes=1;closes<=4;closes++) {
        GrCydQueue q={0},ref={0};GrCydRuntime r={0},rr={0};
        int32_t pcm[2*N],expected[2*N];CydState state;
        assert(gr_cyd_submit(&q,remote(CYD_SET_PRESET,preset,0)));
        assert(gr_cyd_submit(&q,remote(CYD_NOTE,48,127)));
        block(&q,&r,pcm);assert(r.owner==CYD_ORBIT_OWNER_REMOTE&&r.state.gate);
        rr=r;ref.revision=q.revision=UINT32_MAX-1u;
        gr_cyd_retire(&q);assert(gr_cyd_submit(&q,panel(GRP_PLAY,0,0)));
        assert(gr_cyd_submit(&ref,remote(GCO_LOSS,0,0)));
        assert(gr_cyd_submit(&ref,panel(GRP_PLAY,0,0)));
        for(unsigned i=1;i<closes;i++) {
            /* A new session can queue ordinary work before its own close. */
            assert(gr_cyd_submit(&q,remote(CYD_SET_PARAMETER,0,127)));
            assert(gr_cyd_submit(&q,remote(CYD_NOTE,59,127)));
            gr_cyd_retire(&q);assert(gr_cyd_submit(&ref,remote(GCO_LOSS,0,0)));
        }
        assert(!gr_cyd_read(&q,&r,&state));
        block(&q,&r,pcm);block(&ref,&rr,expected);
        unsigned sounding=0;for(unsigned i=0;i<2u*N;i++)sounding+=pcm[i]!=0;
        printf("retirement preset=%u closes=%u sounding=%u/%u gate=%u owner=%u\n",preset,closes,sounding,2u*N,r.state.gate,r.owner);
        assert(!memcmp(pcm,expected,sizeof pcm)&&sounding>0);
        assert(r.state.gate&&r.owner==CYD_ORBIT_OWNER_PANEL);
        assert(gr_cyd_read(&q,&r,&state)&&state.revision==(q.revision&16383u));
        assert(gr_cyd_submit(&q,remote(CYD_NOTE,48,127)));
        block(&q,&r,pcm);assert(r.owner==CYD_ORBIT_OWNER_REMOTE&&r.state.gate);
        gr_cyd_retire(&q);block(&q,&r,pcm);silent(pcm);
    }
    GrCydQueue q={0};GrCydRuntime r={0};int32_t pcm[2*N];
    /* Full retained queue: the ninth slot is a LOSS or global mute, never
     * a normal command. Repeated retirement consumes no additional slot. */
    for(unsigned i=0;i<GCO_CAPACITY;i++)assert(gr_cyd_submit(&q,panel(GRP_KEY,i,0)));
    gr_cyd_retire(&q);assert(q.count==GCO_CAPACITY+1u);
    for(unsigned i=0;i<32;i++)gr_cyd_retire(&q);
    assert(q.count==GCO_CAPACITY+1u&&q.events[GCO_CAPACITY].kind==GCO_LOSS);
    for(unsigned i=0;i<GCO_CAPACITY;i++)assert(q.events[i].kind==GCO_PANEL&&q.events[i].panel.x==i);
    assert(!gr_cyd_submit(&q,panel(GRP_PLAY,0,0)));
    assert(gr_cyd_submit(&q,remote(CYD_PANIC,0,0)));gr_cyd_retire(&q);
    assert(q.count==GCO_CAPACITY+1u&&q.events[GCO_CAPACITY].kind==CYD_PANIC);
    block(&q,&r,pcm);silent(pcm);
    assert(gr_cyd_submit(&q,remote(CYD_NOTE,48,127)));block(&q,&r,pcm);
    gr_cyd_retire(&q);assert(gr_cyd_submit(&q,panel(GRP_PLAY,0,0)));
    for(unsigned i=0;i<GCO_CAPACITY-2u;i++)assert(gr_cyd_submit(&q,panel(GRP_KEY,i,0)));
    assert(q.count==GCO_CAPACITY);
    assert(gr_cyd_submit(&q,panel(GRP_HOME,0,0)));gr_cyd_retire(&q);
    assert(q.count==GCO_CAPACITY+1u&&q.events[0].kind==GCO_LOSS);
    assert(q.events[GCO_CAPACITY].kind==GCO_PANEL&&(q.events[GCO_CAPACITY].panel.flags&GRP_HOME));
    block(&q,&r,pcm);silent(pcm);assert(!r.state.gate);
    puts("PASS: ordered retirement, stale remote discard, fresh remote ownership, revision wrap, bounded safety slot and global mute");
}
int main(void) {
    retirement_order();
    legacy_compare();
    GrCydQueue q={0};GrCydRuntime r={0};GrPanelQueue pq={0};GrPanelRuntime ref={0};
    int32_t pcm[2*N],expected[2*N];CydState state;
    assert(!gr_cyd_read(&q,&r,&state));
    assert(gr_cyd_submit(&q,panel(GRP_PLAY|GRP_SEQ,0,0)));
    assert(gr_panel_submit(&pq,(GrPanelEvent){GRP_PLAY|GRP_SEQ,0,0}));
    unsigned sounding=0;
    for(unsigned i=0;i<300;i++) {
        /* Remote late release/lease must be bit-exact no-ops for panel-owned
         * autonomous gestures; actual-axis edits and resume match standalone. */
        if(i==10){assert(gr_cyd_submit(&q,remote(CYD_NOTE,r.note,0)));assert(gr_cyd_submit(&q,remote(GCO_LOSS,0,0)));}
        if(i==20){assert(gr_cyd_submit(&q,remote(CYD_SET_PARAMETER,0,113)));assert(gr_panel_submit(&pq,(GrPanelEvent){GRP_KEY,113,0}));}
        if(i==21){assert(gr_cyd_submit(&q,panel(0,0,-9)));assert(gr_panel_submit(&pq,(GrPanelEvent){0,0,-9}));}
        if(i==40){assert(gr_cyd_submit(&q,panel(GRP_RESUME,0,0)));assert(gr_panel_submit(&pq,(GrPanelEvent){GRP_RESUME,0,0}));}
        block(&q,&r,pcm);memset(expected,0,sizeof expected);gr_panel_boundary(&pq,&ref,expected,N);
        assert(!memcmp(pcm,expected,sizeof pcm));assert(gr_cyd_read(&q,&r,&state));
        assert(state.values[0]==ref.target.orbit.x&&state.values[1]==ref.target.orbit.y&&state.gate==ref.target.orbit.gate);
        for(unsigned j=0;j<2u*N;j++)sounding+=pcm[j]!=0;
    }
    assert(sounding>100000u);
    /* Full queue: refuse normal overflow, reserve loss, preserve local gate.
     * Later global panic supersedes loss, then loss cannot erase panic. */
    for(unsigned i=0;i<GCO_CAPACITY;i++)assert(gr_cyd_submit(&q,remote(CYD_SET_PARAMETER,0,i)));
    assert(!gr_cyd_submit(&q,remote(CYD_NOTE,48,127)));assert(!gr_cyd_read(&q,&r,&state));
    assert(gr_cyd_submit(&q,remote(GCO_LOSS,0,0)));assert(gr_cyd_submit(&q,remote(GCO_LOSS,0,0)));
    assert(q.count==GCO_CAPACITY+1u);block(&q,&r,pcm);assert(r.state.gate&&r.owner==CYD_ORBIT_OWNER_PANEL);
    for(unsigned i=0;i<GCO_CAPACITY;i++)assert(gr_cyd_submit(&q,remote(CYD_SET_PARAMETER,1,i)));
    assert(gr_cyd_submit(&q,remote(GCO_LOSS,0,0)));assert(gr_cyd_submit(&q,panel(GRP_HOME,0,0)));assert(gr_cyd_submit(&q,remote(GCO_LOSS,0,0)));
    block(&q,&r,pcm);silent(pcm);assert(!r.state.gate&&!r.state.output_peak&&!r.panel.target.performance.left);
    /* Ordered old remote note/loss/new panel start; then remote takeover
     * and expiry clear the actual PCM tail. No stale producer axes. */
    assert(gr_cyd_submit(&q,remote(CYD_SET_PRESET,2,0)));assert(gr_cyd_submit(&q,remote(CYD_NOTE,48,127)));
    assert(gr_cyd_submit(&q,remote(GCO_LOSS,0,0)));assert(gr_cyd_submit(&q,panel(GRP_PLAY,0,0)));
    block(&q,&r,pcm);assert(r.state.gate&&r.owner==CYD_ORBIT_OWNER_PANEL&&r.state.preset==2);
    assert(gr_cyd_submit(&q,remote(CYD_NOTE,59,127)));assert(gr_cyd_submit(&q,remote(CYD_NOTE,59,0)));
    assert(gr_cyd_submit(&q,remote(GCO_LOSS,0,0)));block(&q,&r,pcm);silent(pcm);
    assert(!r.state.gate&&!r.state.output_peak&&r.owner==CYD_ORBIT_OWNER_NONE);
    assert(!gr_cyd_submit(&q,remote(CYD_SET_PARAMETER,2,1)));assert(!gr_cyd_submit(&q,remote(CYD_NOTE,60,1)));
    /* New reset lifetime: old pending remote work cannot run after loss;
     * local events and explicit global mute retain order. */
    GrCydQueue retired={0};GrCydRuntime rr={0};
    assert(gr_cyd_submit(&retired,panel(GRP_PLAY,0,0)));
    assert(gr_cyd_submit(&retired,remote(CYD_SET_PRESET,2,0)));
    assert(gr_cyd_submit(&retired,remote(CYD_NOTE,48,127)));
    gr_cyd_retire(&retired);assert(retired.count==2);
    block(&retired,&rr,pcm);assert(rr.state.gate&&rr.owner==CYD_ORBIT_OWNER_PANEL&&rr.state.preset==0);
    assert(gr_cyd_submit(&retired,remote(CYD_NOTE,48,127)));
    block(&retired,&rr,pcm);assert(rr.owner==CYD_ORBIT_OWNER_REMOTE);
    for(unsigned i=0;i<GCO_CAPACITY;i++)assert(gr_cyd_submit(&retired,remote(CYD_NOTE,49,127)));
    gr_cyd_retire(&retired);assert(retired.count==1);
    block(&retired,&rr,pcm);silent(pcm);assert(!rr.state.gate);
    assert(gr_cyd_submit(&retired,panel(GRP_PLAY,0,0)));
    assert(gr_cyd_submit(&retired,remote(CYD_PANIC,0,0)));
    gr_cyd_retire(&retired);block(&retired,&rr,pcm);silent(pcm);assert(!rr.state.gate);
    printf("PASS: generation retirement of pending remote events preserves panel and explicit panic\n");
    printf("PASS: 77100 exact standalone stereo frames; %u sounding samples; ordered CY1 axes, panel ownership, reserved safety, readback and remote lease\n",sounding);
}
