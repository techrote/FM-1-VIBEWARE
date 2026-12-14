#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include "voxform.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#ifdef __linux__
#include <signal.h>
#endif
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "audition_wav.h"

static void le(FILE *f, uint32_t x, unsigned n) { while (n--) { fputc((int)(x & 255u), f); x >>= 8; } }

static int wav_open(FILE *f) {
    if (!f) return 0;
    fwrite("RIFF",1,4,f); le(f,36,4); fwrite("WAVEfmt ",1,8,f); le(f,16,4); le(f,1,2); le(f,1,2);
    le(f,VF_RATE,4); le(f,VF_RATE*2u,4); le(f,2,2); le(f,16,2); fwrite("data",1,4,f); le(f,0,4); return !ferror(f);
}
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


static int render(const char *path, vf_plan *plan, unsigned midi, unsigned rate, unsigned whisper, unsigned morph, unsigned tilt, unsigned articulation) {
    SpeechWav out; FILE *f = speech_wav_open(&out,path);
    vf_synth s; int16_t block[256]; uint32_t frames=0; unsigned guard=0;
    if (!f || !wav_open(f)) { if(f) speech_wav_finish(&out,f,0); return 0; }
    vf_init(&s,VF_RATE,0x13579bdu);
    if (!vf_set_controls(&s,midi,rate,whisper,morph,tilt,articulation) || !vf_start(&s,plan)) { speech_wav_finish(&out,f,0); return 0; }
    while (vf_busy(&s) && guard++ < 20000u) {
        vf_render(&s,block,256);
        for (unsigned i=0;i<256u;i++) le(f,(uint16_t)block[i],2);
        frames += 256u;
    }
    return wav_close(&out,f,frames,!vf_busy(&s));
}

static void test(void) {
    vf_plan a,b; vf_synth x,y; int16_t xa[257], xb[257]; uint64_t nonzero=0, diff=0; int peak=0;
    assert(vf_plan_text(&a,"hello machine voice") == 0 && a.count > 8);
    assert(vf_plan_phonemes(&b,"HH EH1 L OW2 SIL M AH SH IY N") == 0 && b.count == 10);
    assert(vf_plan_phonemes(&b,"AA0 AE1 AH2") == 0 && b.count == 3);
    assert(b.segments[0].stress == 0 && b.segments[1].stress == 1 && b.segments[2].stress == 2);
    assert(vf_plan_phonemes(&b,"AY1 EY0 OY2 AW ER") == 0 && b.count == 10);
    assert(b.segments[0].phoneme==VF_PH_AE && b.segments[1].phoneme==VF_PH_IH && b.segments[0].stress==1 && b.segments[1].stress==0);
    assert(b.segments[2].phoneme==VF_PH_EH && b.segments[3].phoneme==VF_PH_IY && b.segments[2].stress==0);
    assert(b.segments[4].stress==2 && b.segments[6].stress==1 && b.segments[8].phoneme==VF_PH_UH && b.segments[9].phoneme==VF_PH_R);
    assert(vf_plan_text(&b,"") == 2 && b.count == 0);
    assert(vf_plan_phonemes(&b,"NOPE") == -1 && b.count == 0);
    assert(vf_plan_text(&b,"bad @ input") == -1 && b.count == 0);
    assert(vf_plan_text(&b,"A small offline speech instrument should remain responsive while it receives commands, changes voice settings, survives stream transitions, and continues to produce bounded deterministic audio without relying on a network connection.") == 0);
    assert(!b.truncated && b.count < VF_MAX_SEGMENTS);
    assert(!vf_plan_append(&a,VF_PH_AA,1,0,0));
    { vf_plan bad=a; bad.segments[0].phoneme=VF_PH_COUNT; vf_init(&x,VF_RATE,7); assert(!vf_start(&x,&bad)); }
    vf_init(&x,VF_RATE,7); vf_init(&y,VF_RATE,7);
    assert(vf_set_controls(&x,57,100,0,128,128,180));
    assert(vf_set_controls(&y,57,100,0,128,128,180));
    assert(vf_start(&x,&a)); assert(vf_start(&y,&a)); assert(!vf_start(&x,&a));
    while (vf_busy(&x)) {
        vf_render(&x,xa,257); vf_render(&y,xb,1); vf_render(&y,xb+1,256);
        assert(!memcmp(xa,xb,sizeof xa));
        for(unsigned i=0;i<257;i++){int v=xa[i]; if(v<0)v=-v; if(v>peak)peak=v; nonzero += v!=0;}
    }
    assert(!vf_busy(&y)); assert(nonzero>10000 && peak>1000 && peak<=32767);
    vf_init(&x,VF_RATE,7); vf_init(&y,VF_RATE,7); vf_set_controls(&x,57,100,0,128,128,180); vf_set_controls(&y,64,100,210,230,220,40);
    assert(vf_start(&x,&a) && vf_start(&y,&a));
    for(unsigned k=0;k<500;k++){vf_render(&x,xa,257);vf_render(&y,xb,257);for(unsigned i=0;i<257;i++)diff+=xa[i]!=xb[i];}
    assert(diff>10000);
    vf_cancel(&x); vf_render(&x,xa,257); for(unsigned i=0;i<257;i++) assert(xa[i]==0);
    vf_init(&x,VF_RATE,9); vf_init(&y,VF_RATE,9); vf_set_controls(&x,57,100,0,128,128,180); vf_set_controls(&y,57,100,0,128,128,180);
    assert(vf_set_synthesis_mode(&x,0) && vf_set_synthesis_mode(&y,1)); assert(vf_plan_text(&b,"hello voice") == 0); assert(vf_start(&x,&b) && vf_start(&y,&b));
    diff=0; for(unsigned k=0;k<80;k++){vf_render(&x,xa,257);vf_render(&y,xb,257);for(unsigned i=0;i<257;i++)diff+=xa[i]!=xb[i];} assert(diff>1000);
    /* Morph is sampled at the next phonetic boundary, not held until a new phrase event. */
    vf_init(&x,VF_RATE,11); vf_init(&y,VF_RATE,11);
    vf_set_controls(&x,57,100,0,128,128,180); vf_set_controls(&y,57,100,0,128,128,180);
    vf_set_synthesis_mode(&x,1); vf_set_synthesis_mode(&y,1);
    assert(vf_plan_text(&b,"machine voice") == 0); assert(b.count>2 && vf_start(&x,&b) && vf_start(&y,&b));
    vf_render(&x,xa,128);vf_render(&y,xb,128);assert(!memcmp(xa,xb,sizeof(int16_t)*128));
    vf_set_controls(&x,57,100,0,255,128,180);
    while(x.segment_index==0 && vf_busy(&x)){int16_t sx,sy;vf_render(&x,&sx,1);vf_render(&y,&sy,1);assert(sx==sy);}
    assert(x.segment_index==1 && y.segment_index==1);
    diff=0;for(unsigned k=0;k<8;k++){vf_render(&x,xa,257);vf_render(&y,xb,257);for(unsigned i=0;i<257;i++)diff+=xa[i]!=xb[i];}
    assert(diff>256);
    vf_cancel(&x);
    assert(vf_trigger_phoneme(&x,VF_PH_AA,2)); vf_render(&x,xa,257); assert(vf_busy(&x)); vf_cancel(&x);
    /* Phrase repeat is explicit and bounded; disabling it lets the current pass finish. */
    vf_init(&x,VF_RATE,13); assert(vf_set_controls(&x,57,100,0,128,128,180));
    assert(vf_set_repeat(&x,1) && vf_start(&x,&a));
    for(unsigned k=0;k<500;k++)vf_render(&x,xa,257);
    assert(vf_busy(&x));
    assert(vf_set_repeat(&x,0));
    {unsigned guard=0;while(vf_busy(&x)&&guard++<1000u)vf_render(&x,xa,257);assert(!vf_busy(&x));}
    assert(!vf_set_repeat(&x,2));
    assert(!vf_set_controls(&x,20,100,0,0,0,0));
    printf("VOXFORM deterministic partition/nonzero PASS: segments=%u peak=%d nonzero=%llu contrast=%llu state=%zu plan=%zu\n",
           a.count,peak,(unsigned long long)nonzero,(unsigned long long)diff,sizeof x,sizeof a);
}

static void bench(void) {
    vf_plan p; vf_synth s; int16_t block[256]; uint64_t frames=0; clock_t start,end,p0,p1;
    char longtext[VF_TEXT_MAX+1]; const char *phrase="the quick machine voice articulates a synthetic vowel phrase";
    unsigned pos=0; const unsigned plans=10000; uint64_t planned_segments=0;
    p0=clock();for(unsigned i=0;i<plans;i++){assert(vf_plan_text(&p,phrase)==0);planned_segments+=p.count;}p1=clock();
    double planner=(double)(p1-p0)/(double)CLOCKS_PER_SEC;if(planner<=0.0)planner=1e-9;
    while(pos+2u<VF_TEXT_MAX){longtext[pos++]='x';longtext[pos++]=' ';}
    longtext[pos]=0;
    assert(vf_plan_text(&p,longtext)==1 && p.truncated && p.count==VF_MAX_SEGMENTS);
    vf_init(&s,VF_RATE,123); vf_set_controls(&s,57,200,128,128,128,128); assert(vf_start(&s,&p));
    start=clock(); while(vf_busy(&s)){vf_render(&s,block,256);frames+=256;} end=clock();
    double sec=(double)(end-start)/(double)CLOCKS_PER_SEC; if(sec<=0.0)sec=1e-9;
    printf("VOXFORM host benchmark: planning=%u plans/%.6f CPU s = %.1f plans/CPU-s, mean-segments=%.1f; render=%llu frames/%.6f CPU s = %.1f frames/CPU-s; synth=%zu plan=%zu worst-plan=%u\n",
        plans,planner,(double)plans/planner,(double)planned_segments/plans,(unsigned long long)frames,sec,(double)frames/sec,sizeof s,sizeof p,p.count);
}

static int number(const char *s,long lo,long hi,long *v){char *end;errno=0;long n=strtol(s,&end,10);if(errno==ERANGE||!*s||*end||n<lo||n>hi)return 0;*v=n;return 1;}

int main(int argc,char **argv){
    vf_plan plan; long v[6]; int status;
    if(argc==2 && !strcmp(argv[1],"--test")){test();return 0;}
    if(argc==2 && !strcmp(argv[1],"--bench")){bench();return 0;}
    if(argc!=10 || (strcmp(argv[1],"--text") && strcmp(argv[1],"--phonemes"))){
        fputs("usage: voxform --text|--phonemes OUT.wav INPUT MIDI RATE_PERCENT WHISPER MORPH TILT ARTICULATION\n",stderr);return 2;
    }
    const long lo[6]={36,50,0,0,0,0}, hi[6]={84,200,255,255,255,255};
    for(unsigned i=0;i<6;i++)if(!number(argv[i+4],lo[i],hi[i],&v[i]))return 2;
    status=!strcmp(argv[1],"--text")?vf_plan_text(&plan,argv[3]):vf_plan_phonemes(&plan,argv[3]);
    if(status<0 || status==2){fprintf(stderr,"planner refused input: %d\n",status);return 2;}
#ifdef __linux__
    /* Keep file-size-limit failures on the checked WAV cleanup path. */
    struct sigaction action = {0};
    action.sa_handler = SIG_IGN;
    if (sigemptyset(&action.sa_mask) || sigaction(SIGXFSZ, &action, NULL)) {
        perror("WAV SIGXFSZ setup"); return 1;
    }
#endif
    if(!render(argv[2],&plan,(unsigned)v[0],(unsigned)v[1],(unsigned)v[2],(unsigned)v[3],(unsigned)v[4],(unsigned)v[5]))return 1;
    printf("VOXFORM rendered %u segments%s -> %s\n",plan.count,plan.truncated?" (truncated)":"",argv[2]);
    return 0;
}
