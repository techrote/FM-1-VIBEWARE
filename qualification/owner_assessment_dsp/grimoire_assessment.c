/* Focused owner-assessment qualification of the actual Grimoire C core.
 * This is hosted DSP evidence. It makes no hardware callback-time, listening,
 * panel, boot, DAC, recovery or physical acceptance claim. */
#include "../../instruments/grimoire/orbit.h"
#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    uint64_t frames, squared, limiter, outside;
    int64_t sum;
    int32_t peak, max_step, previous;
    uint32_t hash;
} Stats;
static unsigned failures;
static uint64_t rendered;
static void check(int condition,const char *message) {
    if(!condition){fprintf(stderr,"FAIL: %s\n",message);failures++;}
}
static int32_t magnitude(int32_t v){return v<0?-v:v;}
static void stats_add(Stats *s,const int16_t *pcm,size_t n) {
    for(size_t i=0;i<n;i++){
        int32_t v=pcm[i],a=magnitude(v),d=magnitude(v-s->previous);
        if(a>s->peak)s->peak=a;
        if(d>s->max_step)s->max_step=d;
        s->previous=v;s->sum+=v;s->squared+=(uint64_t)(v*v);
        s->limiter+=(a==28000);s->outside+=(a>27648);
        s->hash^=(uint16_t)v;s->hash*=16777619u;s->frames++;
    }
}
static void render(Orbit *o,int16_t *pcm,size_t n) {
    orbit_render(o,pcm,n);rendered+=n;
}
static void steady(unsigned preset,unsigned x,unsigned y,Stats *s) {
    Orbit o;int16_t pcm[240];orbit_reset(&o,preset);
    orbit_xy(&o,x,y);orbit_gate(&o,1);
    /* One second to discard envelope/filter startup, four measured seconds. */
    for(unsigned b=0;b<100;b++)render(&o,pcm,240);
    s->previous=pcm[239];s->hash=2166136261u;
    for(unsigned b=0;b<400;b++){render(&o,pcm,240);stats_add(s,pcm,240);}
}
static void partition_and_lifecycle(unsigned preset) {
    Orbit a,b;int16_t whole[4096],split[4096],pcm[64];
    orbit_reset(&a,preset);orbit_xy(&a,127,127);orbit_gate(&a,1);b=a;
    render(&a,whole,4096);
    size_t offset=0;
    const size_t sizes[]={1,13,64,147,257,511};
    for(unsigned i=0;offset<4096;i++){
        size_t n=sizes[i%6];if(n>4096-offset)n=4096-offset;
        render(&b,split+offset,n);offset+=n;
    }
    check(!memcmp(whole,split,sizeof whole),"PCM independent of render partition");
    check(!memcmp(&a,&b,sizeof a),"state independent of render partition");
    b=a;render(&a,NULL,0);check(!memcmp(&a,&b,sizeof a),"zero frames preserve state");
    orbit_gate(&a,0);
    for(unsigned i=0;i<64;i++)render(&a,pcm,64);
    check(a.env==0,"gate release finishes within 4096 core samples");
    for(unsigned i=0;i<64;i++)check(pcm[i]==0,"released tail is silent");
    orbit_gate(&a,1);render(&a,pcm,64);check(a.env!=0,"explicit re-arm works");
    orbit_panic(&a);render(&a,pcm,64);
    for(unsigned i=0;i<64;i++)check(pcm[i]==0,"panic is immediately silent");
    check(a.gate==0&&a.env==0&&a.energy==0,"panic clears sound state");
    orbit_xy(&a,UINT_MAX,UINT_MAX);
    check(a.x==127&&a.y==127,"unsigned control extremes clamp");
    orbit_gate(&a,UINT_MAX);check(a.gate==1,"nonzero gate is normalized");
    orbit_reset(&a,UINT_MAX);
    check(a.preset==0&&a.x==48&&a.y==70&&!a.gate,"invalid preset has safe defaults");
    render(&a,pcm,64);
    for(unsigned i=0;i<64;i++)check(pcm[i]==0,"reset is predictably stopped");
}
static Stats rapid_controls(unsigned preset) {
    Orbit a;Stats s={0};int16_t pcm[64];
    orbit_reset(&a,preset);orbit_gate(&a,1);s.hash=2166136261u;
    /* Every normalized XY pair at 375 changes/s. This exceeds panel speed. */
    for(unsigned x=0;x<128;x++)for(unsigned y=0;y<128;y++){
        orbit_xy(&a,x,(x&1u)?127u-y:y);
        render(&a,pcm,64);stats_add(&s,pcm,64);
    }
    /* Exercise full-distance material and pitch changes under a held gate. */
    for(unsigned i=0;i<4096;i++){
        orbit_xy(&a,(i&2u)?127u:0u,(i&1u)?127u:0u);
        render(&a,pcm,64);stats_add(&s,pcm,64);
    }
    return s;
}
static void u16(FILE *f,uint32_t n){fputc((int)(n&255u),f);fputc((int)((n>>8)&255u),f);}
static void u32(FILE *f,uint32_t n){u16(f,n);u16(f,n>>16);}
static int write_demo(const char *prefix,unsigned preset) {
    char name[1024];const char *names[]={"amber","iron","abyss"};
    int length=snprintf(name,sizeof name,"%s-%s.wav",prefix,names[preset]);
    if(length<0||(size_t)length>=sizeof name)return 0;
    FILE *f=fopen(name,"wb");if(!f)return 0;
    const uint32_t frames=ORBIT_RATE*6u;
    fwrite("RIFF",1,4,f);u32(f,36u+frames*2u);fwrite("WAVEfmt ",1,8,f);
    u32(f,16);u16(f,1);u16(f,1);u32(f,ORBIT_RATE);u32(f,ORBIT_RATE*2u);
    u16(f,2);u16(f,16);fwrite("data",1,4,f);u32(f,frames*2u);
    Orbit o;int16_t pcm[240];orbit_reset(&o,preset);orbit_gate(&o,1);
    for(unsigned b=0;b<600;b++){
        if(b==200)orbit_xy(&o,80,40);
        if(b==300)orbit_xy(&o,48,100);
        if(b==400)orbit_xy(&o,48,70);
        if(b==500)orbit_gate(&o,0);
        render(&o,pcm,240);
        for(unsigned i=0;i<240;i++)u16(f,(uint16_t)pcm[i]);
    }
    int ok=!ferror(f);if(fclose(f)!=0)ok=0;return ok;
}
int main(int argc,char **argv) {
    if(argc>2){fprintf(stderr,"usage: %s [WAV_PREFIX]\n",argv[0]);return 2;}
    clock_t start=clock();
    uint64_t limiter=0,outside=0,scan_frames=0;
    unsigned scan_cases=0;int32_t scan_peak=0;double max_dc=0.0;
    printf("{\n  \"evidence\": \"hosted actual C core; physical not run\",\n");
    printf("  \"defaults\": [\n");
    for(unsigned p=0;p<3;p++){
        Stats s={0};steady(p,48,70,&s);
        double mean=(double)s.sum/(double)s.frames;
        printf("    {\"preset\": %u, \"frames\": %" PRIu64 ", \"peak\": %" PRId32 ", \"rms\": %.6f, \"mean_pcm\": %.6f, \"limiter_samples\": %" PRIu64 ", \"fnv32\": \"%08" PRIx32 "\"}%s\n",
            p,s.frames,s.peak,sqrt((double)s.squared/(double)s.frames),mean,s.limiter,s.hash,p==2?"":",");
        check(s.squared!=0,"each default preset produces sound");
        limiter+=s.limiter;outside+=s.outside;
        partition_and_lifecycle(p);
        if(argc==2)check(write_demo(argv[1],p),"write actual-core audition WAV");
    }
    printf("  ],\n");
    for(unsigned p=0;p<3;p++)for(unsigned note=0;note<24;note++)for(unsigned axis=0;axis<3;axis++){
        const unsigned ys[]={0,70,127};Stats s={0};
        unsigned x=(note*127u+22u)/23u;steady(p,x,ys[axis],&s);
        limiter+=s.limiter;outside+=s.outside;scan_frames+=s.frames;scan_cases++;
        if(s.peak>scan_peak)scan_peak=s.peak;
        double dc=fabs((double)s.sum/(double)s.frames);if(dc>max_dc)max_dc=dc;
    }
    printf("  \"pitch_material_scan\": {\"cases\": %u, \"measured_frames\": %" PRIu64 ", \"peak\": %" PRId32 ", \"max_absolute_mean_pcm\": %.6f},\n",scan_cases,scan_frames,scan_peak,max_dc);
    printf("  \"rapid_controls\": [\n");
    for(unsigned p=0;p<3;p++){
        Stats s=rapid_controls(p);limiter+=s.limiter;outside+=s.outside;
        printf("    {\"preset\": %u, \"xy_pairs\": 16384, \"full_distance_changes\": 4096, \"frames\": %" PRIu64 ", \"peak\": %" PRId32 ", \"max_sample_step\": %" PRId32 ", \"fnv32\": \"%08" PRIx32 "\"}%s\n",
            p,s.frames,s.peak,s.max_step,s.hash,p==2?"":",");
    }
    printf("  ],\n");
    check(limiter==0,"normal controls never reach the emergency output limiter");
    check(outside==0,"pre-filter gain preserves the proven 27648 PCM bound");
    check(max_dc<512.0,"steady scan mean remains below 1.563 percent full scale");
    printf("  \"total_limiter_samples\": %" PRIu64 ",\n  \"outside_gain_bound\": %" PRIu64 ",\n  \"rendered_core_frames\": %" PRIu64 ",\n  \"host_cpu_seconds\": %.6f,\n  \"failures\": %u\n}\n",
        limiter,outside,rendered,(double)(clock()-start)/CLOCKS_PER_SEC,failures);
    return failures?1:0;
}
