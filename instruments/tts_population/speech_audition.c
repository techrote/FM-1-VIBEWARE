/* Host-only actual-core audition. No target/transport or shared runtime changes. */
#include "population.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

static int number(const char *s, unsigned lo, unsigned hi, uint8_t *out) {
    char *end; unsigned long n;
    if (!*s) return 0;
    for (const char *p=s; *p; ++p) if (*p<'0'||*p>'9') return 0;
    errno=0; n=strtoul(s,&end,10);
    if (errno||*end||n<lo||n>hi) return 0;
    *out=(uint8_t)n; return 1;
}
static int le(FILE *f, uint32_t x, unsigned n) {
    for (unsigned i=0;i<n;++i,x>>=8) if(fputc((int)(x&255u),f)==EOF)return 0;
    return 1;
}
static int header(FILE *f,uint32_t frames) {
    return fwrite("RIFF",1,4,f)==4&&le(f,36u+2u*frames,4)&&
        fwrite("WAVEfmt ",1,8,f)==8&&le(f,16,4)&&le(f,1,2)&&le(f,1,2)&&
        le(f,VF_RATE,4)&&le(f,VF_RATE*2,4)&&le(f,2,2)&&le(f,16,2)&&
        fwrite("data",1,4,f)==4&&le(f,2u*frames,4);
}
static int silence(FILE *f,Chimera *v,uint32_t *frames,unsigned n) {
    for(unsigned i=0;i<n;++i)if(cv_next(v)!=0||!le(f,0,2))return 0;
    *frames+=n;return 1;
}
static int phrase(FILE *f,Chimera *v,const vf_plan *p,CvControls c,uint32_t *total) {
    uint32_t frames=0; unsigned peak=0;
    if(!cv_controls(v,c)||!cv_start(v,p))return 0;
    /* A valid SIL/PAU-only plan is a timed rest, not a failed render. */
    int expect_silence = c.effort == 0;
    if (!expect_silence) {
        expect_silence = 1;
        for (unsigned i=0;i<p->count;++i)
            if (p->segments[i].phoneme != VF_PH_SIL) { expect_silence=0; break; }
    }
    while(cv_busy(v)) {
        if(frames>=VF_RATE*400u||v->carrier.segment_index!=v->harmonic.segment_index||
           v->carrier.segment_pos!=v->harmonic.segment_pos)return 0;
        int16_t x=cv_next(v);unsigned mag=(unsigned)(x<0?-(int)x:x);
        if(mag>16000u||!le(f,(uint16_t)x,2))return 0;
        if(mag>peak)peak=mag;
        ++frames;
    }
    if(!frames||(expect_silence?peak!=0:peak==0))return 0;
    printf("start=%u frames=%u peak=%u\n",(unsigned)*total,(unsigned)frames,peak);
    *total+=frames;return 1;
}
static int herald(FILE *f,Chimera *v,uint8_t style,uint32_t *frames) {
    const ShEvent events[]={
        {SH_VERSION,0,SH_SIGNAL,1,1,1,0},
        {SH_VERSION,0,SH_SIGNAL,1,1,2,0},
        {SH_VERSION,0,SH_CHANGE,3,2,3,1},
        {SH_VERSION,0,SH_CHANGE,3,2,3,2},
        {SH_VERSION,0,SH_ACK,3,3,4,3},
        {SH_VERSION,0,SH_CANCEL,0,0,5,4},
        {SH_VERSION,0,SH_SIGNAL,1,1,6,0}
    };
    const int expected[]={SH_PLANNED,SH_SUPPRESSED,SH_REFUSED,SH_PLANNED,SH_PLANNED,SH_PLANNED,SH_PLANNED};
    ShContext ctx;sh_init(&ctx);ShPolicy policy={style,57,100,0,0};
    for(unsigned i=0;i<sizeof events/sizeof events[0];++i){
        vf_plan p;CvControls c;
        int got=sh_plan(&ctx,&events[i],&policy,&p,&c);
        if(got!=expected[i]||!ctx.seen[0]||ctx.last[0].revision!=(i==2?2u:events[i].revision)||
           ctx.active[0]!=(i!=5))return 0;
        printf("event=%u revision=%u result=%d start=%u\n",i,(unsigned)events[i].revision,got,(unsigned)*frames);
        if(got==SH_PLANNED&&!phrase(f,v,&p,c,frames))return 0;
        if(!silence(f,v,frames,VF_RATE/4u))return 0;
    }
    return 1;
}
int main(int argc,char **argv) {
    vf_plan plan;CvControls c={57,100,128,128,35,180,50};uint8_t style=0;
    int h=argc==4&&!strcmp(argv[1],"herald");
    if(h){if(!number(argv[3],0,4,&style))goto usage;}
    else {
        if(argc!=11||(strcmp(argv[1],"text")&&strcmp(argv[1],"phonemes")))goto usage;
        if(!number(argv[4],36,84,&c.pitch)||!number(argv[5],50,200,&c.rate)||
           !number(argv[6],0,255,&c.formant)||!number(argv[7],0,255,&c.identity)||
           !number(argv[8],0,255,&c.breath)||!number(argv[9],0,255,&c.effort)||
           !number(argv[10],0,255,&c.roughness))goto usage;
        if((!strcmp(argv[1],"text")?vf_plan_text(&plan,argv[3]):vf_plan_phonemes(&plan,argv[3]))!=0||
           !vf_plan_valid(&plan)||plan.truncated){fputs("Invalid or truncated speech plan\n",stderr);return 2;}
    }
    FILE *f=fopen(argv[2],"wbx");if(!f){perror("Create new WAV");return 2;}
    Chimera v;cv_init(&v,12345u);uint32_t frames=0;
    int ok=header(f,0)&&(h?herald(f,&v,style,&frames):phrase(f,&v,&plan,c,&frames));
    cv_panic(&v);ok=ok&&silence(f,&v,&frames,VF_RATE/2u)&&fseek(f,0,SEEK_SET)==0&&header(f,frames);
    if(fclose(f)!=0)ok=0;
    if(!ok){remove(argv[2]);fputs("Render failed\n",stderr);return 1;}
    printf("total=%u rate=%u\n",(unsigned)frames,VF_RATE);return 0;
usage:
    fputs("speech_audition text|phonemes new.wav 'payload' pitch rate formant identity breath effort roughness\n"
          "speech_audition herald new.wav style(0..4)\n",stderr);return 2;
}
