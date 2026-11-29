#include "pattern_transform.h"
#include <assert.h>
#include <stdio.h>

static unsigned bits(unsigned mask) {
    unsigned k=0;while(mask){k+=mask&1u;mask>>=1;}return k;
}
static unsigned oracle_rotate(unsigned mask,unsigned n,int shift) {
    unsigned out=0;
    for(unsigned i=0;i<n;i++)if(mask&(1u<<i)) {
        int j=(int)i+shift;while(j<0)j+=(int)n;while(j>=(int)n)j-=(int)n;
        out|=1u<<(unsigned)j;
    }
    return out;
}
static void setup(cm_state *s,cm_sample_score *p,unsigned preset) {
    cm_scene scene;cm_scene_bank bank={0};cm_reset(s,17,preset);cm_start(s);
    cm_scene_capture(&scene,s);assert(cm_scene_put(&bank,0,&scene));
    assert(cm_sample_score_begin(p,s,&bank,10));
}
static const int32_t turns[]={INT32_MIN,-17,-1,0,1,17,INT32_MAX};
static const int32_t densities[]={INT32_MAX,-16,-1,0,1,16,INT32_MIN};
static unsigned relative_oracle(unsigned mask,unsigned n,int32_t rotation,int32_t delta,unsigned anchor) {
    int64_t density=(int64_t)bits(mask)+delta;
    if(density<0)density=0;
    if(density>(int64_t)n)density=n;
    unsigned out=mask;
    if((unsigned)density!=bits(mask)) {
        out=0;
        for(unsigned j=0;j<(unsigned)density;j++)out|=1u<<((anchor+j*n/(unsigned)density)%n);
    }
    return oracle_rotate(out,n,(int)(rotation%(int32_t)n));
}
static void relative_controls(void) {
    cm_state s;cm_sample_score score={0};cm_reset(&s,17,0);
    unsigned masks=0,frames=0,changed=0,unchanged=0;uint32_t trace=2166136261u;
    for(unsigned n=1;n<=16;n++)for(unsigned mask=0;mask<(1u<<n);mask++)for(unsigned k=0;k<7;k++) {
        unsigned anchor=(mask+k)%n;uint16_t out=0xffffu;
        assert(cm_pattern(&s,0,n,mask));
        unsigned expect=relative_oracle(mask,n,turns[k],densities[k],anchor);
        assert(cm_transform_relative(&score,&s,0,turns[k],densities[k],anchor,&out)==
            (expect==mask?CM_KNOB_UNCHANGED:CM_KNOB_CHANGED));
        assert(out==expect);masks++;
    }
    for(unsigned preset=0;preset<3;preset++)for(unsigned lane=0;lane<CM_LANES;lane++)for(unsigned k=0;k<7;k++) {
        cm_state a,b;cm_sample_score x={0},y={0};setup(&a,&x,preset);setup(&b,&y,preset);
        int16_t pa[1200],pb[1200];
        cm_sample_score_render(&x,&a,pa,257);cm_sample_score_render(&y,&b,pb,257);
        assert(!memcmp(pa,pb,257*sizeof *pa));
        unsigned n=a.lane[lane].length,old=a.lane[lane].mask,anchor=k%n;
        uint16_t out=0xffffu;
        assert(cm_transform_relative(&x,&a,lane,0,0,n,&out)==CM_KNOB_REJECT&&out==0xffffu);
        assert(cm_transform_relative(&x,&a,CM_LANES,0,0,0,&out)==CM_KNOB_REJECT&&out==0xffffu);
        assert(!memcmp(&a,&b,sizeof a)&&!memcmp(&x,&y,sizeof x));
        unsigned expect=relative_oracle(old,n,turns[k],densities[k],anchor);
        assert(cm_transform_relative(&x,&a,lane,turns[k],densities[k],anchor,&out)==
            (expect==old?CM_KNOB_UNCHANGED:CM_KNOB_CHANGED));
        assert(out==expect);
        if(expect!=old){assert(cm_pattern(&b,lane,n,expect));cm_sample_score_cancel(&y);changed++;}else unchanged++;
        assert(!memcmp(&a,&b,sizeof a)&&!memcmp(&x,&y,sizeof x));
        for(unsigned block=0;block<20;block++) {
            cm_sample_score_render(&x,&a,pa,1200);cm_sample_score_render(&y,&b,pb,1200);
            assert(!memcmp(pa,pb,sizeof pa)&&!memcmp(&a,&b,sizeof a)&&!memcmp(&x,&y,sizeof x));
            for(unsigned i=0;i<1200;i++)trace=(trace^(uint16_t)pa[i])*16777619u;
            frames+=1200;
        }
        cm_stop(&a);cm_sample_score_render(&x,&a,pa,1200);
        for(unsigned i=0;i<1200;i++)assert(!pa[i]);
    }
    printf("relative encoders: %u masks, %u effective / %u unchanged score cases, %u exact PCM frames, trace %08lx\n",masks,changed,unchanged,frames,(unsigned long)trace);
}
int main(void) {
    unsigned rotations=0,spreads=0,frames=0,changed=0,unchanged=0;
    uint32_t trace=2166136261u;
    cm_state s;cm_sample_score score={0};cm_reset(&s,17,0);
    for(unsigned n=1;n<=16;n++)for(unsigned mask=0;mask<(1u<<n);mask++) {
        for(int shift=-15;shift<=15;shift++) {
            assert(cm_pattern(&s,0,n,mask));uint16_t out=0;
            cm_pattern_transform c={CM_PATTERN_ROTATE,0,shift,0};
            unsigned expect=oracle_rotate(mask,n,shift);
            assert(cm_transform_apply(&score,&s,&c,&out)==(expect==mask?CM_KNOB_UNCHANGED:CM_KNOB_CHANGED));
            assert(out==expect&&bits(out)==bits(mask));rotations++;
        }
    }
    for(unsigned n=1;n<=16;n++)for(unsigned k=0;k<=n;k++)for(unsigned a=0;a<n;a++) {
        assert(cm_pattern(&s,0,n,0));uint16_t out=65535;
        cm_pattern_transform c={CM_PATTERN_SPREAD,0,(int)k,a};
        assert(cm_transform_apply(&score,&s,&c,&out)==(k?CM_KNOB_CHANGED:CM_KNOB_UNCHANGED));
        assert(bits(out)==k&&out<(1u<<n));
        if(k) {
            assert(out&(1u<<a));unsigned last=0,seen=0;
            for(unsigned j=0;j<=n;j++)if(out&(1u<<((a+j)%n))) {
                if(j){unsigned gap=j-last;assert(gap==n/k||gap==(n+k-1u)/k);seen++;}last=j;
            }
            assert(seen==k);
        }spreads++;
    }
    for(unsigned preset=0;preset<3;preset++)for(unsigned lane=0;lane<3;lane++)for(unsigned offset=0;offset<1200;offset+=37) {
        cm_state a,b;cm_sample_score x={0},y={0};setup(&a,&x,preset);setup(&b,&y,preset);
        int16_t pa[1200],pb[1200];cm_sample_score_render(&x,&a,pa,offset);cm_sample_score_render(&y,&b,pb,offset);
        assert(!memcmp(pa,pb,offset*sizeof *pa));
        unsigned n=a.lane[lane].length,old=a.lane[lane].mask;
        cm_pattern_transform bad[]={{99,lane,0,0},{CM_PATTERN_ROTATE,3,0,0},{CM_PATTERN_ROTATE,lane,-16,0},{CM_PATTERN_ROTATE,lane,16,0},{CM_PATTERN_ROTATE,lane,0,1},{CM_PATTERN_SPREAD,lane,-1,0},{CM_PATTERN_SPREAD,lane,(int)n+1,0},{CM_PATTERN_SPREAD,lane,0,n}};
        for(unsigned j=0;j<sizeof bad/sizeof *bad;j++) {
            uint16_t out=12345;assert(cm_transform_apply(&x,&a,&bad[j],&out)==CM_KNOB_REJECT&&out==12345);
            assert(!memcmp(&a,&b,sizeof a)&&!memcmp(&x,&y,sizeof x));
        }
        cm_pattern_transform c={CM_PATTERN_ROTATE,lane,0,0};uint16_t out=0;
        assert(cm_transform_apply(&x,&a,&c,&out)==CM_KNOB_UNCHANGED&&out==old);
        assert(!memcmp(&x,&y,sizeof x)&&!memcmp(&a,&b,sizeof a));unchanged++;
        c.amount=1;unsigned expected=oracle_rotate(old,n,1);
        assert(cm_transform_apply(&x,&a,&c,&out)==CM_KNOB_CHANGED&&out==expected);
        assert(cm_pattern(&b,lane,n,expected));cm_sample_score_cancel(&y);changed++;
        assert(!memcmp(&a,&b,sizeof a)&&!memcmp(&x,&y,sizeof x));
        for(unsigned block=0;block<8;block++) {
            cm_sample_score_render(&x,&a,pa,1200);cm_sample_score_render(&y,&b,pb,1200);
            assert(!memcmp(pa,pb,sizeof pa)&&!memcmp(&a,&b,sizeof a));
            for(unsigned i=0;i<1200;i++)trace=(trace^(uint16_t)pa[i])*16777619u;
            frames+=1200;
        }
        c.kind=CM_PATTERN_SPREAD;c.amount=0;c.anchor=0;
        assert(cm_transform_apply(&x,&a,&c,&out)==CM_KNOB_CHANGED&&out==0);
        assert(cm_pattern(&b,lane,n,0));assert(!memcmp(&a,&b,sizeof a));
        cm_stop(&a);cm_sample_score_render(&x,&a,pa,1200);
        for(unsigned i=0;i<1200;i++)assert(!pa[i]);
    }
    printf("pattern transforms: %u rotations, %u spreads, %u effective / %u unchanged score cases, %u exact PCM frames, trace %08lx\n",rotations,spreads,changed,unchanged,frames,(unsigned long)trace);
    relative_controls();
    return 0;
}
