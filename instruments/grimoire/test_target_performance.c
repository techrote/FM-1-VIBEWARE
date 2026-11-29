#include "target_performance.h"
#include "rate.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t trace=2166136261u;
static unsigned cases,blocks,frames,completed;
static unsigned seen[147];
typedef struct { GrTargetPerformance t; VwRate r; } Actual;
typedef struct { GrTargetPerformance t; uint32_t out,generated; int16_t sample; } Oracle;
static void render(Actual *a,Oracle *b,unsigned n,int silence) {
    while(n){
        unsigned k=n>503u?503u:n;
        uint32_t start=b->out, end=start+k;
        uint32_t need=((end-1u)*80u)/147u+1u;
        int16_t core[503];
        assert(need>=b->generated&&need-b->generated<=503u);
        grp_render(&b->t.performance,&b->t.orbit,core,need-b->generated);
        for(uint32_t i=start;i<end;i++){
            uint32_t index=i*80u/147u;
            int16_t expected=index<b->generated?b->sample:core[index-b->generated];
            seen[a->r.phase]=1;
            int16_t v=vw_rate_step(&a->r,grt_next,&a->t);
            assert(v==expected);if(silence)assert(v==0);
            trace=(trace^(uint16_t)v)*16777619u;frames++;
        }
        if(need>b->generated)b->sample=core[need-b->generated-1u];
        b->out=end;b->generated=need;
        assert(a->r.phase==end*80u%147u);
        assert(!memcmp(&a->t.orbit,&b->t.orbit,sizeof(Orbit)));
        assert(!memcmp(&a->t.performance,&b->t.performance,sizeof(GrPanelPerformance)));
        GrTargetSnapshot s=grt_snapshot(&a->t);
        const Orbit *o=&b->t.orbit;const GrPanelPerformance *p=&b->t.performance;
        assert(s.ticks==o->ticks&&s.energy==o->energy&&s.left==p->left);
        assert(s.x==o->x&&s.y==o->y&&s.preset==o->preset&&s.gate==o->gate);
        assert(s.phase==p->ribbon.phase&&s.speed==p->ribbon.speed&&s.manual==p->ribbon.manual&&s.blend==p->ribbon.blend);
        assert(s.direction==(p->ribbon.speed?p->ribbon.direction:0));
        n-=k;blocks++;
    }
}
static void flush(Actual *a,Oracle *b) {
    vw_rate_clear(&a->r);b->out=0;b->generated=0;b->sample=0;
}
static void reset(Actual *a,Oracle *b,unsigned preset) {
    assert(grp_reset(&a->t.performance,&a->t.orbit,preset));
    assert(grp_reset(&b->t.performance,&b->t.orbit,preset));flush(a,b);
}
static void gate(Actual *a,Oracle *b,unsigned on) {
    orbit_gate(&a->t.orbit,on);orbit_gate(&b->t.orbit,on);
}
static void arm(Actual *a,Oracle *b,unsigned shape,unsigned speed,int dir) {
    assert(grp_start(&a->t.performance,shape,speed,dir,1));
    assert(grp_start(&b->t.performance,shape,speed,dir,1));
}
static void panic(Actual *a,Oracle *b) {
    grp_panic(&a->t.performance,&a->t.orbit);grp_panic(&b->t.performance,&b->t.orbit);flush(a,b);
}
int main(void) {
    for(unsigned p=0;p<3;p++)for(unsigned shape=0;shape<3;shape++)
    for(unsigned speed=1;speed<=4;speed*=2)for(int dir=-1;dir<=1;dir+=2)
    for(unsigned phase=0;phase<147;phase++){
        Actual a={0};Oracle b={0};reset(&a,&b,p);gate(&a,&b,1);arm(&a,&b,shape,speed,dir);
        render(&a,&b,883u+phase,0);
        unsigned x=b.t.orbit.x,y=b.t.orbit.y;
        assert(grt_axis(&a.t,2,0)==GR_EDIT_INVALID);
        assert(grt_axis(&a.t,1,128)==GR_EDIT_INVALID);
        assert(grt_axis(&a.t,1,y)==GR_EDIT_UNCHANGED);
        assert(!a.t.performance.ribbon.manual);
        unsigned nx=(x+37u)%128u;
        assert(grt_axis(&a.t,0,nx)==GR_EDIT_CHANGED);
        assert(grs_take(&b.t.performance.ribbon,&b.t.orbit,nx,y));
        render(&a,&b,511,0);
        assert(grp_edit_delta(&a.t.performance,&a.t.orbit,1,INT32_MAX)==(y==127u?0:1));
        if(y!=127u)assert(grs_take(&b.t.performance.ribbon,&b.t.orbit,nx,127));
        render(&a,&b,997,0);
        grp_resume(&a.t.performance,&a.t.orbit);grp_resume(&b.t.performance,&b.t.orbit);
        render(&a,&b,1103,0);gate(&a,&b,0);render(&a,&b,601,0);
        panic(&a,&b);render(&a,&b,313,1);
        reset(&a,&b,(p+1u)%3u);gate(&a,&b,1);render(&a,&b,509,0);cases++;
    }
    /* Complete every factory trajectory, including release-free terminal hold. */
    for(unsigned p=0;p<3;p++)for(unsigned shape=0;shape<3;shape++)
    for(unsigned speed=1;speed<=4;speed*=2)for(int dir=-1;dir<=1;dir+=2){
        Actual a={0};Oracle b={0};reset(&a,&b,p);gate(&a,&b,1);arm(&a,&b,shape,speed,dir);
        render(&a,&b,a.t.performance.left*147u/80u+147u,0);
        assert(!a.t.performance.left&&!a.t.performance.ribbon.speed&&a.t.orbit.gate);
        unsigned x=a.t.orbit.x,y=a.t.orbit.y;render(&a,&b,997,0);
        assert(a.t.orbit.x==x&&a.t.orbit.y==y);completed++;
    }
    for(unsigned i=0;i<147;i++)assert(seen[i]);
    printf("PASS %u cases, %u complete gestures, %u blocks, %u exact PCM frames, 147 phases, trace %08x\n",cases,completed,blocks,frames,trace);
    return 0;
}
