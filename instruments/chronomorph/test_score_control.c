#include "score_control.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

static unsigned checks, sounding;
static uint32_t trace=2166136261u;
static void same(cm_state *a,cm_sample_score *p,cm_state *b,cm_sample_score *q) {
    assert(!memcmp(a,b,sizeof *a));
    assert(!memcmp(p,q,sizeof *p));
}
static void compare(cm_state *a,cm_sample_score *p,cm_state *b,cm_sample_score *q,unsigned n) {
    int16_t x[1201],y[1201];
    assert(n<=1201);
    assert(cm_sample_score_render(p,a,x,n)==cm_sample_score_render(q,b,y,n));
    assert(!memcmp(x,y,n*sizeof *x)); same(a,p,b,q);
    unsigned nz=0;
    for(unsigned i=0;i<n;i++){nz+=(x[i]!=0);trace=(trace^(uint16_t)x[i])*16777619u;}
    sounding+=(nz!=0);checks++;
}
static void advance(cm_state *a,cm_sample_score *p,cm_state *b,cm_sample_score *q,unsigned n) {
    while(n){unsigned k=n>1201?1201:n;compare(a,p,b,q,k);n-=k;}
}
static void setup(cm_state *a,cm_sample_score *p,unsigned preset,uint32_t seed) {
    cm_scene_bank bank={0}; cm_scene v;
    cm_reset(a,seed,preset);cm_start(a);cm_scene_capture(&v,a);
    /* Exact, intentionally representable knob values, distinct next cue. */
    v.bpm=40;v.warp=-60;v.variation=0;
    assert(cm_scene_put(&bank,0,&v));
    v.bpm=220;v.warp=60;v.variation=100;v.length[1]=16;v.mask[1]=0xaaaa;
    assert(cm_scene_put(&bank,2,&v));
    assert(cm_controls(a,40,-60,0));
    memset(p,0,sizeof *p);assert(cm_sample_score_begin(p,a,&bank,1));
}
static int value(const cm_state *s,unsigned k){return k==0?s->bpm:k==1?s->warp:s->variation;}
int main(void) {
    const uint32_t seeds[]={0,17,UINT32_MAX};
    const unsigned offsets[]={0,1,1199,1200,1201,23999,24000,24001,25199};
    unsigned cases=0,edits=0;
    for(unsigned preset=0;preset<3;preset++)for(unsigned z=0;z<3;z++)
    for(unsigned t=0;t<sizeof offsets/sizeof *offsets;t++)for(unsigned k=0;k<6;k++) {
        cm_state a,b;cm_sample_score p,q;setup(&a,&p,preset,seeds[z]);b=a;q=p;
        advance(&a,&p,&b,&q,offsets[t]);
        cm_knob_readback out={.applied=-999,.canonical=255};
        assert(cm_score_knob_edit(&p,&a,CM_KNOB_BPM,128,&out)==CM_KNOB_REJECT);
        assert(out.applied==-999&&out.canonical==255);
        assert(cm_score_pattern_edit(&p,&a,3,1,0)==CM_KNOB_REJECT);
        assert(cm_score_pattern_edit(&p,&a,0,0,0)==CM_KNOB_REJECT);
        assert(cm_score_pattern_edit(&p,&a,0,17,0)==CM_KNOB_REJECT);
        assert(cm_score_pattern_edit(&p,&a,0,16,65536)==CM_KNOB_REJECT);
        same(&a,&p,&b,&q);
        if(k<3){
            uint8_t code; assert(cm_knob_encode((cm_knob)k,value(&a,k),&code));
            assert(cm_score_knob_edit(&p,&a,(cm_knob)k,code,&out)==CM_KNOB_UNCHANGED);
            assert(out.applied==value(&b,k)&&out.canonical==code);
        }else{
            unsigned lane=k-3;
            assert(cm_score_pattern_edit(&p,&a,lane,a.lane[lane].length,a.lane[lane].mask)==CM_KNOB_UNCHANGED);
        }
        same(&a,&p,&b,&q);compare(&a,&p,&b,&q,0);compare(&a,&p,&b,&q,1);
        if(k<3){
            unsigned code=value(&b,k)==(k==0?40:k==1?-60:0)?127u:0u;
            int v=code?(k==0?220:k==1?60:100):(k==0?40:k==1?-60:0);
            assert(cm_score_knob_edit(&p,&a,(cm_knob)k,code,&out)==CM_KNOB_CHANGED);
            assert(out.applied==v&&out.canonical==code);
            assert(cm_controls(&b,k==0?(unsigned)v:b.bpm,k==1?v:b.warp,k==2?(unsigned)v:b.variation));
        }else{
            unsigned lane=k-3,mask=b.lane[lane].mask==0x5555?0xaaaa:0x5555;
            assert(cm_score_pattern_edit(&p,&a,lane,16,mask)==CM_KNOB_CHANGED);
            assert(cm_pattern(&b,lane,16,mask));
        }
        cm_sample_score_cancel(&q);same(&a,&p,&b,&q);
        assert(a.playing&&!cm_score_peek(&p.cursor));
        advance(&a,&p,&b,&q,2501);edits++;cases++;
    }
    /* Readback is not a command. A non-representable local BPM must stay
     * exact until a user actually submits a normalized edit. */
    unsigned inexact=0;
    for(unsigned bpm=40;bpm<=220;bpm++){
        cm_state a;cm_sample_score p;setup(&a,&p,0,17);
        assert(cm_controls(&a,bpm,a.warp,a.variation));
        cm_knob_readback out;int decoded;
        assert(cm_knob_read(&a,CM_KNOB_BPM,&out)&&out.applied==(int)bpm);
        assert(cm_knob_decode(CM_KNOB_BPM,out.canonical,&decoded));
        assert(a.bpm==bpm&&cm_score_peek(&p.cursor));
        if(decoded!=(int)bpm){inexact++;assert(cm_score_knob_edit(&p,&a,CM_KNOB_BPM,out.canonical,&out)==CM_KNOB_CHANGED);assert(a.bpm==decoded&&!cm_score_peek(&p.cursor));}
    }
    assert(cases==486&&edits==cases&&inexact==53&&sounding);
    printf("score edit: %u cases / %u exact PCM and state blocks (%u sounding), %u effective takeovers, %u inexact readbacks; trace %08lx\n",cases,checks,sounding,edits,inexact,(unsigned long)trace);
    return 0;
}
