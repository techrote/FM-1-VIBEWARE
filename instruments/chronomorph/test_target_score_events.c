/* Exercise the actual frozen PLATFORM audio runtime from #32, not a second
 * emulator or an ingress implementation. This is native host PCM evidence. */
#include "score_event.h"
#include "chrono_runtime.h"
#include <assert.h>
#include <stdio.h>

static uint32_t trace=2166136261u;
static unsigned blocks,frames,sounding;
static void same(const CmRuntime *a,const CmRuntime *b) {
    assert(!memcmp(&a->core,&b->core,sizeof a->core));
    assert(!memcmp(&a->score,&b->score,sizeof a->score));
    assert(a->rate.phase==b->rate.phase&&a->rate.sample==b->rate.sample&&a->rate.valid==b->rate.valid);
    assert(a->owner==b->owner&&a->retiring==b->retiring);
}
static void compare(CmRuntime *a,CmRuntime *b,unsigned n) {
    int32_t x[4096]={0},y[4096]={0};
    assert(n<=2048);
    cm_runtime_audio(a,x,n);cm_runtime_audio(b,y,n);
    assert(!memcmp(x,y,n*2u*sizeof *x));same(a,b);
    for(unsigned i=0;i<n;i++) {
        assert(x[2*i]==x[2*i+1]);sounding+=(x[2*i]!=0);
        trace=(trace^(uint32_t)x[2*i])*16777619u;
    }
    blocks++;frames+=n;
}
static void setup(CmRuntime *a,unsigned preset) {
    cm_scene_bank bank={0};cm_scene scene;
    assert(cm_runtime_reset(a,preset,17)&CM_PERF_FLUSH);
    assert(cm_runtime_transport(a,CM_ORIGIN_PANEL,CM_TRANSPORT_START)==CM_PERF_ACCEPT);
    cm_scene_capture(&scene,&a->core);
    scene.bpm=40;scene.warp=-60;scene.variation=0;
    assert(cm_scene_put(&bank,0,&scene));
    scene.bpm=220;scene.warp=60;scene.variation=100;
    assert(cm_scene_put(&bank,1,&scene));
    assert(cm_runtime_score_begin(a,&bank,1));
}
int main(void) {
    unsigned cases=0,invalid=0,unchanged=0,changed=0,phases[147]={0};
    for(unsigned preset=0;preset<3;preset++)for(unsigned phase=1;phase<=147;phase++)
    for(unsigned k=0;k<6;k++) {
        CmRuntime a={0},b={0};setup(&a,preset);setup(&b,preset);
        compare(&a,&b,phase);assert(a.rate.phase<147u);phases[a.rate.phase]=1;
        cm_score_edit_readback out={.applied=-99,.mask=65535,.canonical=255};
        const cm_score_edit bad[]={{UINT32_MAX,0,0,0},{CM_SCORE_EDIT_KNOB,3,0,0},
            {CM_SCORE_EDIT_KNOB,0,128,0},{CM_SCORE_EDIT_KNOB,0,0,1},
            {CM_SCORE_EDIT_PATTERN,3,1,0},{CM_SCORE_EDIT_PATTERN,0,0,0},
            {CM_SCORE_EDIT_PATTERN,0,17,0},{CM_SCORE_EDIT_PATTERN,0,16,65536}};
        for(unsigned i=0;i<sizeof bad/sizeof *bad;i++) {
            assert(!cm_score_edit_valid(&bad[i]));
            assert(cm_score_edit_apply(&a.score,&a.core,&bad[i],&out)==CM_KNOB_REJECT);
            assert(out.applied==-99&&out.mask==65535&&out.canonical==255);same(&a,&b);invalid++;
        }
        cm_score_edit e={k<3?CM_SCORE_EDIT_KNOB:CM_SCORE_EDIT_PATTERN,k%3,0,0};
        if(k>=3){e.value=a.core.lane[k-3].length;e.mask=a.core.lane[k-3].mask;}
        assert(cm_score_edit_valid(&e));
        assert(cm_score_edit_apply(&a.score,&a.core,&e,&out)==CM_KNOB_UNCHANGED);
        if(k<3)assert(out.applied==(k==0?40:k==1?-60:0)&&out.canonical==0&&!out.mask);
        else assert(out.applied==(int)e.value&&out.mask==e.mask&&!out.canonical);
        same(&a,&b);unchanged++;assert(cm_score_peek(&a.score.cursor));
        const VwRate before=a.rate;
        if(k<3)e.value=127;
        else {e.value=16;e.mask=0xaaaa;}
        assert(cm_score_edit_apply(&a.score,&a.core,&e,&out)==CM_KNOB_CHANGED);
        if(k<3) {
            int v=k==0?220:k==1?60:100;
            assert(out.applied==v&&out.canonical==127&&!out.mask);
            assert(cm_controls(&b.core,k==0?(unsigned)v:b.core.bpm,k==1?v:b.core.warp,k==2?(unsigned)v:b.core.variation));
        } else {
            assert(out.applied==16&&out.mask==0xaaaa&&!out.canonical);
            assert(cm_pattern(&b.core,k-3,16,0xaaaa));
        }
        cm_sample_score_cancel(&b.score);same(&a,&b);changed++;
        assert(a.owner==CM_OWNER_PANEL&&a.core.playing&&!cm_score_peek(&a.score.cursor));
        assert(a.rate.phase==before.phase&&a.rate.sample==before.sample&&a.rate.valid==before.valid);
        compare(&a,&b,0);compare(&a,&b,1);compare(&a,&b,127);compare(&a,&b,2048);
        /* Explicit panic still flushes retained audio, independently of edit. */
        assert(cm_runtime_transport(&a,CM_ORIGIN_PANEL,CM_TRANSPORT_PANIC)&CM_PERF_FLUSH);
        assert(cm_runtime_transport(&b,CM_ORIGIN_PANEL,CM_TRANSPORT_PANIC)&CM_PERF_FLUSH);
        assert(!a.rate.valid&&!a.core.playing&&a.owner==CM_OWNER_NONE);
        int32_t silence[32]={0};cm_runtime_audio(&a,silence,16);
        for(unsigned i=0;i<32;i++)assert(!silence[i]);
        same(&a,&b);cases++;
    }
    for(unsigned i=0;i<147;i++)assert(phases[i]);
    assert(cases==2646&&invalid==cases*8&&unchanged==cases&&changed==cases&&sounding);
    printf("target score events: %u cases / %u invalid / %u unchanged / %u changed / %u PCM blocks / %u frames (%u sounding), 147 rate phases, trace %08lx\n",
           cases,invalid,unchanged,changed,blocks,frames,sounding,(unsigned long)trace);
    return 0;
}
