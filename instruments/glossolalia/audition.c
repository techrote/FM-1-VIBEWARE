#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include "gloss.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#ifdef __linux__
#include <signal.h>
#endif
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../voxform/audition_wav.h"

static void le(FILE *f,uint32_t x,unsigned n){while(n--){fputc((int)(x&255u),f);x>>=8;}}
static int wav_close(SpeechWav *out, FILE *f, uint32_t frames, int complete) {
    int ok = complete && !ferror(f);
    if (ok && fseek(f,4,SEEK_SET)) ok = 0;
    if (ok) { le(f,36u+frames*2u,4); if (ferror(f)) ok = 0; }
    if (ok && fseek(f,40,SEEK_SET)) ok = 0;
    if (ok) { le(f,frames*2u,4); if (ferror(f)) ok = 0; }
    if (ok && fflush(f)) ok = 0;
    if (ferror(f)) ok = 0;
    return speech_wav_finish(out,f,ok);
}
static int render(const char *path,vf_plan *plan,const gl_settings *g,unsigned whisper,unsigned morph){
    SpeechWav out; FILE *f=speech_wav_open(&out,path);vf_synth s;int16_t block[256];uint32_t frames=0;unsigned guard=0;
    if(!f) return 0;
    fwrite("RIFF",1,4,f);le(f,36,4);fwrite("WAVEfmt ",1,8,f);le(f,16,4);le(f,1,2);le(f,1,2);le(f,VF_RATE,4);le(f,VF_RATE*2,4);le(f,2,2);le(f,16,2);fwrite("data",1,4,f);le(f,0,4);
    if(ferror(f)){speech_wav_finish(&out,f,0);return 0;}
    vf_init(&s,VF_RATE,g->seed);if(!vf_set_controls(&s,g->root_midi,100,whisper,morph,180,210)||!vf_start(&s,plan)){speech_wav_finish(&out,f,0);return 0;}
    while(vf_busy(&s)&&guard++<20000u){vf_render(&s,block,256);for(unsigned i=0;i<256u;i++)le(f,(uint16_t)block[i],2);frames+=256u;}
    return wav_close(&out,f,frames,!vf_busy(&s));
}
static void test(void){
    gl_settings g={12345u,120u,12u,52u,0u,160u,160u,0u,0u};vf_plan a,b,c;vf_synth sa,sb;int16_t x[257],y[257];uint64_t diff=0;
    assert(gl_settings_valid(&g));assert(gl_generate(&a,&g));assert(gl_generate(&b,&g));assert(!memcmp(&a,&b,sizeof a));
    assert(a.count>=24u && a.count<=VF_MAX_SEGMENTS);assert(gl_from_text(&c,"hello machine voice",&g));
    assert(gl_from_phonemes(&c,"M AE1 SH IY N",&g));
    gl_mutate(&b,99,255);assert(memcmp(&a,&b,sizeof a));
    g.inventory=3;assert(gl_generate(&c,&g));assert(memcmp(&a,&c,sizeof a));g.inventory=0;
    vf_init(&sa,VF_RATE,7);vf_init(&sb,VF_RATE,7);vf_set_controls(&sa,52,100,0,128,180,210);vf_set_controls(&sb,52,100,0,128,180,210);assert(vf_start(&sa,&a)&&vf_start(&sb,&a));
    while(vf_busy(&sa)){vf_render(&sa,x,257);vf_render(&sb,y,1);vf_render(&sb,y+1,256);assert(!memcmp(x,y,sizeof x));}
    {char longtext[VF_TEXT_MAX+1];unsigned pos=0;while(pos+2u<VF_TEXT_MAX){longtext[pos++]='x';longtext[pos++]=' ';}longtext[pos]=0;assert(!gl_from_text(&c,longtext,&g));}
    g.mutation=220;assert(gl_generate(&b,&g));vf_init(&sa,VF_RATE,7);vf_init(&sb,VF_RATE,7);vf_set_controls(&sa,52,100,0,128,180,210);vf_set_controls(&sb,52,100,180,220,220,80);assert(vf_start(&sa,&a)&&vf_start(&sb,&b));
    for(unsigned k=0;k<400;k++){vf_render(&sa,x,257);vf_render(&sb,y,257);for(unsigned i=0;i<257;i++)diff+=x[i]!=y[i];}assert(diff>20000);
    g.bpm=20;assert(!gl_settings_valid(&g));
    printf("GLOSSOLALIA seeded grammar/quantisation/mutation PASS: segments=%u contrast=%llu plan=%zu settings=%zu\n",a.count,(unsigned long long)diff,sizeof a,sizeof g);
}
static void bench(void){
    gl_settings g={0x12345678u,240u,32u,60u,255u,255u,255u,2u,3u};vf_plan p;vf_synth s;int16_t b[256];
    uint64_t frames=0,planned_segments=0;clock_t p0,p1,a,z;const unsigned plans=5000;
    p0=clock();
    for(unsigned i=0;i<plans;i++){g.seed=0x12345678u+i*2654435761u;assert(gl_generate(&p,&g));planned_segments+=p.count;}
    p1=clock();double plan_sec=(double)(p1-p0)/CLOCKS_PER_SEC;if(plan_sec<=0)plan_sec=1e-9;
    vf_init(&s,VF_RATE,g.seed);vf_set_controls(&s,g.root_midi,200,128,200,180,200);assert(vf_start(&s,&p));
    a=clock();while(vf_busy(&s)){vf_render(&s,b,256);frames+=256;}z=clock();
    double sec=(double)(z-a)/CLOCKS_PER_SEC;if(sec<=0)sec=1e-9;
    printf("GLOSSOLALIA host benchmark: planning=%u plans/%0.6f CPU s = %.1f plans/CPU-s, mean-segments=%.1f; render=%llu frames/%0.6f CPU s = %.1f frames/CPU-s; plan=%zu settings=%zu\n",
        plans,plan_sec,(double)plans/plan_sec,(double)planned_segments/plans,(unsigned long long)frames,sec,(double)frames/sec,sizeof p,sizeof g);
}
static int number(const char*s,long lo,long hi,long*v){char*e;errno=0;long n=strtol(s,&e,10);if(errno==ERANGE||!*s||*e||n<lo||n>hi)return 0;*v=n;return 1;}
int main(int argc,char**argv){
    if(argc==2&&!strcmp(argv[1],"--test")){test();return 0;}if(argc==2&&!strcmp(argv[1],"--bench")){bench();return 0;}
    if(argc<10){fputs("usage: glossolalia --generate OUT.wav SEED SYLLABLES BPM ROOT MUTATION DENSITY WHISPER MORPH\n       glossolalia --text|--phonemes OUT.wav INPUT SEED BPM ROOT MUTATION DENSITY WHISPER MORPH\n",stderr);return 2;}
    gl_settings g;long a[8]={0};vf_plan p;unsigned whisper,morph;int ok=0;
    if(!strcmp(argv[1],"--generate")){
        const long lo[]={1,1,40,36,0,0,0,0},hi[]={2147483647,32,240,84,255,255,255,255};
        if(argc!=11) return 2;
        for(unsigned i=0;i<8;i++) if(!number(argv[i+3],lo[i],hi[i],&a[i])) return 2;
        g.seed=(uint32_t)a[0];g.syllables=(uint8_t)a[1];g.bpm=(uint16_t)a[2];g.root_midi=(uint8_t)a[3];g.mutation=(uint8_t)a[4];g.density=(uint8_t)a[5];g.complexity=g.density;g.scale=0;g.inventory=0;whisper=(unsigned)a[6];morph=(unsigned)a[7];ok=gl_generate(&p,&g);
    }else if(!strcmp(argv[1],"--text")||!strcmp(argv[1],"--phonemes")){
        const long lo[]={1,40,36,0,0,0,0},hi[]={2147483647,240,84,255,255,255,255};
        if(argc!=11) return 2;
        for(unsigned i=0;i<7;i++) if(!number(argv[i+4],lo[i],hi[i],&a[i])) return 2;
        g.seed=(uint32_t)a[0];g.syllables=8;g.bpm=(uint16_t)a[1];g.root_midi=(uint8_t)a[2];g.mutation=(uint8_t)a[3];g.density=(uint8_t)a[4];g.complexity=g.density;g.scale=0;g.inventory=0;whisper=(unsigned)a[5];morph=(unsigned)a[6];ok=!strcmp(argv[1],"--text")?gl_from_text(&p,argv[3],&g):gl_from_phonemes(&p,argv[3],&g);
    }else return 2;
    if(!ok) return 1;
#ifdef __linux__
    /* Keep file-size-limit failures on the checked WAV cleanup path. */
    struct sigaction action = {0};
    action.sa_handler = SIG_IGN;
    if (sigemptyset(&action.sa_mask) || sigaction(SIGXFSZ, &action, NULL)) {
        perror("WAV SIGXFSZ setup"); return 1;
    }
#endif
    if(!render(argv[2],&p,&g,whisper,morph)) return 1;
    printf("GLOSSOLALIA rendered %u segments -> %s\n",p.count,argv[2]);
    return 0;
}
