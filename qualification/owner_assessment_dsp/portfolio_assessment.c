/* Actual-core bounds and lifecycle checks for the assessment's contrasting
 * instruments. Host evidence only; no physical timing or listening claim. */
#include "../../instruments/chronomorph/chrono.h"
#include "../../instruments/ecophon/ecophon.h"
#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
typedef struct { uint64_t n,square,nonzero;int64_t sum;int32_t peak;uint32_t hash; } Meter;
static unsigned failures;
static void require(int yes,const char *what){if(!yes){fprintf(stderr,"FAIL: %s\n",what);failures++;}}
static void meter(Meter *m,const int16_t *a,unsigned n){
    for(unsigned i=0;i<n;i++){int32_t v=a[i],abs=v<0?-v:v;m->n++;m->sum+=v;m->square+=(uint64_t)(v*v);m->nonzero+=(v!=0);if(abs>m->peak)m->peak=abs;m->hash^=(uint16_t)v;m->hash*=16777619u;}
}
static void emit(const Meter *m){
    printf("\"frames\": %" PRIu64 ", \"peak\": %" PRId32 ", \"rms\": %.6f, \"mean_pcm\": %.6f, \"fnv32\": \"%08" PRIx32 "\"",m->n,m->peak,sqrt((double)m->square/m->n),(double)m->sum/m->n,m->hash);
}
static Meter chrono_case(unsigned preset,unsigned bpm,int warp,unsigned variation){
    cm_state a,b;Meter m={0};int16_t x[240],y[240];
    cm_reset(&a,17,preset);require(cm_controls(&a,bpm,warp,variation),"Chronomorph valid controls");
    for(unsigned i=0;i<CM_LANES;i++)require(cm_pattern(&a,i,16,65535),"Chronomorph dense pattern");
    cm_start(&a);b=a;m.hash=2166136261u;
    for(unsigned n=0;n<800;n++){
        cm_render(&a,x,240);cm_render(&b,y,17);cm_render(&b,y+17,223);
        require(!memcmp(x,y,sizeof x)&&!memcmp(&a,&b,sizeof a),"Chronomorph partition identity");
        meter(&m,x,240);
        require(a.master<CM_CYCLE,"Chronomorph bounded master");
        for(unsigned i=0;i<CM_LANES;i++)require(a.lane[i].clock<CM_CYCLE&&a.lane[i].env<=24000,"Chronomorph bounded lane");
    }
    require(m.peak<=18000&&m.nonzero,"Chronomorph three-voice headroom");
    b=a;require(!cm_controls(&a,UINT_MAX,0,0)&&!memcmp(&a,&b,sizeof a),"Chronomorph invalid BPM atomicity");
    require(!cm_controls(&a,120,INT_MIN,0)&&!memcmp(&a,&b,sizeof a),"Chronomorph invalid warp atomicity");
    require(!cm_controls(&a,120,0,UINT_MAX)&&!memcmp(&a,&b,sizeof a),"Chronomorph invalid variation atomicity");
    require(!cm_pattern(&a,CM_LANES,16,1)&&!cm_pattern(&a,0,0,0)&&!cm_pattern(&a,0,16,65536)&&!memcmp(&a,&b,sizeof a),"Chronomorph invalid pattern atomicity");
    cm_stop(&a);b=a;cm_render(&a,x,240);
    require(!memcmp(&a,&b,sizeof a),"Chronomorph stop freezes clocks/state");
    for(unsigned i=0;i<240;i++)require(x[i]==0,"Chronomorph stop silence");
    cm_start(&a);cm_render(&a,x,240);require(a.playing,"Chronomorph restart");
    return m;
}
static void eco_bounds(const Eco *e){
    for(unsigned i=0;i<ECO_AGENTS;i++)require(e->a[i].energy<=ECO_CAP&&e->a[i].envelope<=3000&&e->a[i].patch<ECO_PATCHES&&e->a[i].trait<16,"Ecophon agent bounds");
    for(unsigned i=0;i<ECO_PATCHES;i++)require(e->resource[i]<=ECO_CAP,"Ecophon resource bounds");
}
static Meter eco_case(unsigned preset,unsigned fertility,unsigned sharing,unsigned pressure){
    Eco a,b;Meter m={0};int16_t x[240],y[240];
    eco_reset(&a,42,preset);eco_controls(&a,fertility,sharing,pressure,0);b=a;m.hash=2166136261u;
    for(unsigned n=0;n<2400;n++){
        eco_render(&a,x,240);eco_render(&b,y,17);eco_render(&b,y+17,223);
        require(!memcmp(x,y,sizeof x)&&!memcmp(&a,&b,sizeof a),"Ecophon partition identity");
        meter(&m,x,240);eco_bounds(&a);
    }
    require(m.peak<=24000&&m.nonzero,"Ecophon eight-agent headroom and initial sound");
    eco_mute(&a,UINT_MAX);eco_render(&a,x,240);
    for(unsigned i=0;i<240;i++)require(x[i]==0,"Ecophon mute silence");
    eco_controls(&a,UINT_MAX,UINT_MAX,UINT_MAX,UINT_MAX);
    require(a.fertility==255&&a.sharing==255&&a.pressure==255&&a.ablation==1,"Ecophon invalid unsigned controls clamp");
    eco_mute(&a,0);eco_render(&a,x,240);eco_bounds(&a);
    return m;
}
static Meter eco_dense_species(void){
    Eco a;Meter m={0};int16_t x[240];eco_reset(&a,42,0);eco_controls(&a,255,255,0,1);
    /* Explicit valid-state stress fixture, not a claim that reset begins here.
     * Ablation freezes ecology; every agent has the maximum allowed envelope.
     * This isolates species-1 waveform DC from births and energy transients. */
    EcoAgent template=a.a[0];
    for(unsigned i=0;i<ECO_AGENTS;i++){
        a.a[i]=template;a.a[i].species=1;a.a[i].energy=3000;a.a[i].envelope=3000;
        a.a[i].patch=(uint8_t)(i%ECO_PATCHES);a.a[i].phase=i*0x1f123bb5u;
    }
    m.hash=2166136261u;
    for(unsigned i=0;i<400;i++){eco_render(&a,x,240);meter(&m,x,240);eco_bounds(&a);}
    require(m.peak<=24000,"Ecophon dense state keeps mixer headroom");
    require(fabs((double)m.sum/m.n)<64.0,"Ecophon dense species-1 fixture is centered");
    return m;
}
int main(void){
    static const unsigned eco_values[4][3]={{180,200,40},{0,0,255},{255,255,0},{255,0,255}};
    printf("{\n  \"evidence\": \"hosted actual C cores; physical not run\",\n  \"chronomorph_extremes\": [\n");
    for(unsigned p=0;p<3;p++)for(unsigned c=0;c<8;c++){
        unsigned bpm=(c&1)?220u:40u,variation=(c&4)?100u:0u;int warp=(c&2)?60:-60;
        Meter m=chrono_case(p,bpm,warp,variation);
        printf("    {\"preset\": %u, \"bpm\": %u, \"warp\": %d, \"variation\": %u, ",p,bpm,warp,variation);emit(&m);printf("}%s\n",p==2&&c==7?"":",");
    }
    printf("  ],\n  \"ecophon_controls\": [\n");
    for(unsigned p=0;p<3;p++)for(unsigned c=0;c<4;c++){
        Meter m=eco_case(p,eco_values[c][0],eco_values[c][1],eco_values[c][2]);
        printf("    {\"preset\": %u, \"fertility\": %u, \"sharing\": %u, \"pressure\": %u, ",p,eco_values[c][0],eco_values[c][1],eco_values[c][2]);emit(&m);printf("}%s\n",p==2&&c==3?"":",");
    }
    Meter dense=eco_dense_species();
    printf("  ],\n  \"ecophon_dense_species1_fixture\": {");emit(&dense);
    printf("},\n  \"failures\": %u\n}\n",failures);
    return failures?1:0;
}
