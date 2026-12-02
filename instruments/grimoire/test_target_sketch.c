#include "target_sketch.h"
#include "rate.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const uint8_t a[8][2]={{20,18},{42,34},{64,48},{84,62},{108,76},{84,90},{60,104},{36,118}};
static const uint8_t b[8][2]={{104,110},{80,92},{42,18},{16,94},{60,120},{112,32},{84,18},{46,76}};
static const uint8_t invalid[8][2]={{20,18},{42,34},{64,48},{84,62},{108,76},{84,90},{60,104},{36,128}};
enum { FRAMES=132300, PANIC=110250 };
static int16_t edited[FRAMES],control[FRAMES];
static uint32_t trace=2166136261u;
static unsigned compared,contrasts;
typedef struct {GrTargetPerformance t;VwRate rate;} Player;
static void init(Player *p,unsigned preset) {
    memset(p,0,sizeof(*p));assert(grp_reset(&p->t.performance,&p->t.orbit,preset));
    orbit_gate(&p->t.orbit,1);
}
static void render(Player *p,int16_t *out,unsigned n) {
    for(unsigned i=0;i<n;i++)out[i]=vw_rate_step(&p->rate,grt_next,&p->t);
}
/* Independent rational-index oracle: render the required core samples in
 * batches, then apply causal sample hold. No target rate callback is used. */
typedef struct {GrTargetPerformance t;uint32_t out,generated;int16_t last;} Oracle;
static void compare(Player *p,Oracle *o,int16_t *out,unsigned n) {
    while(n){
        unsigned k=n>487u?487u:n;
        uint32_t end=o->out+k,need=(end-1u)*80u/147u+1u;
        int16_t native[487];
        assert(need>=o->generated&&need-o->generated<=487u);
        grp_render(&o->t.performance,&o->t.orbit,native,need-o->generated);
        render(p,out,k);
        for(unsigned i=0;i<k;i++){
            uint32_t index=(o->out+i)*80u/147u;
            int16_t want=index<o->generated?o->last:native[index-o->generated];
            assert(out[i]==want);trace=(trace^(uint16_t)out[i])*16777619u;compared++;
        }
        if(need>o->generated)o->last=native[need-o->generated-1u];
        o->out=end;o->generated=need;
        assert(!memcmp(&p->t.orbit,&o->t.orbit,sizeof(Orbit)));
        assert(!memcmp(&p->t.performance,&o->t.performance,sizeof(GrPanelPerformance)));
        out+=k;n-=k;
    }
}
static void replace_ref(Oracle *o,const uint8_t path[8][2]) {
    GrSampleRibbon *r=&o->t.performance.ribbon;
    memcpy(r->path,path,sizeof(r->path));
    if(!r->manual){r->blend=8;r->from_x=o->t.orbit.x;r->from_y=o->t.orbit.y;}
}
static void journey(unsigned preset,int direction,int change,int16_t *out) {
    Player p;Oracle o={0};init(&p,preset);o.t=p.t;
    compare(&p,&o,out,22050);
    assert(grt_sketch_replace(&p.t,b)==GR_EDIT_INVALID);
    assert(grt_sketch_start(&p.t,invalid,2,direction,4)==GR_EDIT_INVALID);
    assert(grt_sketch_start(&p.t,a,0,direction,4)==GR_EDIT_INVALID);
    assert(grt_sketch_start(&p.t,a,2,direction,0)==GR_EDIT_INVALID);
    assert(!memcmp(&p.t,&o.t,sizeof(p.t)));
    assert(grt_sketch_start(&p.t,a,2,direction,4)==GR_EDIT_CHANGED);
    assert(grs_arm(&o.t.performance.ribbon,a,2,direction));
    o.t.performance.left=128u*GR_SAMPLE_QUANTUM*4u;
    o.t.performance.ribbon.blend=8;o.t.performance.ribbon.from_x=o.t.orbit.x;o.t.performance.ribbon.from_y=o.t.orbit.y;
    compare(&p,&o,out+22050,44100);
    assert(grt_sketch_replace(&p.t,invalid)==GR_EDIT_INVALID);
    assert(grt_sketch_replace(&p.t,a)==GR_EDIT_UNCHANGED);
    assert(!memcmp(&p.t,&o.t,sizeof(p.t)));
    if(change){assert(grt_sketch_replace(&p.t,b)==GR_EDIT_CHANGED);replace_ref(&o,b);}
    compare(&p,&o,out+66150,22050);
    assert(grp_edit_xy(&p.t.performance,&p.t.orbit,11,119)==GR_EDIT_CHANGED);
    assert(grs_take(&o.t.performance.ribbon,&o.t.orbit,11,119));
    if(change){assert(grt_sketch_replace(&p.t,a)==GR_EDIT_CHANGED);replace_ref(&o,a);}
    compare(&p,&o,out+88200,11025);
    assert(p.t.performance.ribbon.manual&&p.t.orbit.x==11&&p.t.orbit.y==119);
    grp_resume(&p.t.performance,&p.t.orbit);grs_resume(&o.t.performance.ribbon,&o.t.orbit);
    compare(&p,&o,out+99225,PANIC-99225);
    grp_panic(&p.t.performance,&p.t.orbit);grp_panic(&o.t.performance,&o.t.orbit);
    vw_rate_clear(&p.rate);o.out=0;o.generated=0;o.last=0;
    compare(&p,&o,out+PANIC,FRAMES-PANIC);
    for(unsigned i=PANIC;i<FRAMES;i++)assert(out[i]==0);
    assert(!p.t.performance.left&&!p.t.orbit.gate);
}
static void complete(void) {
    Player p;init(&p,0);
    assert(grt_sketch_start(&p.t,b,4,-1,1)==GR_EDIT_CHANGED);
    unsigned frames=p.t.performance.left*147u/80u+147u;
    for(unsigned i=0;i<frames;i++)(void)vw_rate_step(&p.rate,grt_next,&p.t);
    assert(!p.t.performance.left&&!p.t.performance.ribbon.speed&&p.t.orbit.gate);
    unsigned x=p.t.orbit.x,y=p.t.orbit.y;
    for(unsigned i=0;i<2000;i++)(void)vw_rate_step(&p.rate,grt_next,&p.t);
    assert(p.t.orbit.x==x&&p.t.orbit.y==y);
}
static void le(FILE *f,uint32_t x,unsigned n) {
    for(unsigned i=0;i<n;i++){assert(fputc((int)(x&255u),f)!=EOF);x>>=8;}
}
static void wav(const char *path,const int16_t *s) {
    FILE *f=fopen(path,"wb");assert(f);
    assert(fwrite("RIFF",1,4,f)==4);le(f,36u+FRAMES*4u,4);
    assert(fwrite("WAVEfmt ",1,8,f)==8);le(f,16,4);le(f,1,2);le(f,2,2);
    le(f,44100,4);le(f,176400,4);le(f,4,2);le(f,16,2);
    assert(fwrite("data",1,4,f)==4);le(f,FRAMES*4u,4);
    for(unsigned i=0;i<FRAMES;i++){le(f,(uint16_t)s[i],2);le(f,(uint16_t)s[i],2);}
    assert(fclose(f)==0);
}
int main(int argc,char **argv) {
    assert(argc==1||argc==3);
    for(unsigned p=0;p<3;p++)for(int d=-1;d<=1;d+=2){
        journey(p,d,0,control);journey(p,d,1,edited);
        assert(!memcmp(control,edited,66150u*sizeof(int16_t)));
        unsigned changed=0;
        for(unsigned i=66150;i<PANIC;i++)if(control[i]!=edited[i])changed++;
        assert(changed>10000);contrasts+=changed;
    }
    complete();
    if(argc==3){wav(argv[1],edited);wav(argv[2],control);}
    printf("PASS 12 authored-path journeys, %u exact target-rate frames, %u changed counterfactual frames, trace %08x\n",compared,contrasts,trace);
    return 0;
}
