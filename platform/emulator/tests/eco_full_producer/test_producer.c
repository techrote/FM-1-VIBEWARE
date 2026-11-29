#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#ifdef ORIGINAL
#include "original.c"
#else
#include "ecophon_app.c"
#endif
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"FAIL poll=%u: %s\n",poll,#x); exit(1); } } while(0)
#define R 44100u
#define CAP (64u*R)
#define BTN(k) (1u<<(k))
static jmp_buf done;
static unsigned poll,part,preset,compare,pos,sounding;
static unsigned long long compared;
static uint32_t hash;
static int32_t reference[2*CAP];
static EcoEnvironment saved;
static void render(unsigned n,int audible) {
    int32_t b[2*257]; unsigned nonzero=0;
    app_audio(b,0);
    CHECK(pos+n<=CAP);
    while(n) {
        unsigned k=n<part?n:part;
        memset(b,0,2*k*sizeof *b);app_audio(b,k);
        for(unsigned i=0;i<k;++i) {
            CHECK(b[2*i]==b[2*i+1]);
            CHECK(b[2*i]>=-32768 && b[2*i]<=32767);
            if(compare) { CHECK(reference[2*pos]==b[2*i]&&reference[2*pos+1]==b[2*i+1]);++compared; }
            else {reference[2*pos]=b[2*i];reference[2*pos+1]=b[2*i+1];}
            nonzero+=b[2*i]!=0; hash=(hash^(uint32_t)b[2*i])*16777619u;
            ++pos;
        }
        n-=k;
    }
    if(audible>=0)CHECK(audible ? nonzero>0 : nonzero==0);
    sounding+=nonzero;
}
static void state(unsigned mode,unsigned playing,unsigned valid) {
    EcoTargetView v=eco_target_view(&runtime.target);
    CHECK(v.mode==mode&&v.playing==playing);
    CHECK(eco_target_memory_view(&runtime.target).valid==valid);
}
static void event(unsigned buttons,unsigned keys,unsigned edges) {
    mock_buttons=buttons;fm1_in.notes=keys;mock_edges=edges;
}
static void platform_poll(void) {
    render(0,-1);event(0,0,0);
    /* The first two polls select the desired regime from reset. */
    switch(poll++) {
    case 0: if(preset>=1)event(BTN(BTN_SEL),0,0);break;
    case 1: if(preset>=2)event(BTN(BTN_SEL),0,0);break;
    case 2: CHECK(runtime.preset==preset);event(BTN(BTN_EDIT),3,0);break;
    case 3: state(ECO_AUTO_HOLD,0,0);break; /* ambiguous capture must be refused */
    case 4: event(0,0,1);break; /* a solitary latched, released edge */
    case 5: state(ECO_AUTO_HOLD,0,1);saved=eco_target_memory_view(&runtime.target).slots[0];event(BTN(BTN_EDIT),0,0);break;
    case 6: event(BTN(BTN_PLAY),1u<<24,0);break;
    case 7: state(ECO_AUTO_HOLD,1,1);render(R,1);event(BTN(BTN_SEQ),0,0);break;
    case 8: state(ECO_AUTO_LIVE,1,1);render(R/2,1);event(BTN(BTN_SEQ),0,0);break;
    case 9: state(ECO_AUTO_SCORE,1,1);render(31*R,1);state(ECO_AUTO_SCORE,1,1);render(R,1);state(ECO_AUTO_HOLD,1,1);CHECK(runtime.target.tide.completed==320);render(R/2,1);event(BTN(BTN_SEQ),0,0);break;
    case 10: state(ECO_AUTO_LIVE,1,1);event(BTN(BTN_SEQ),0,0);break;
    case 11: state(ECO_AUTO_SCORE,1,1);event(BTN(BTN_SEQ),0,0);break;
    case 12: state(ECO_AUTO_ARC,1,1);render(23*R,1);state(ECO_AUTO_ARC,1,1);render(R,1);state(ECO_AUTO_HOLD,1,1);render(R/2,1);event(BTN(BTN_EDIT),0,0);break;
    case 13: event(0,5,0);break; /* ambiguous capture + recall of valid slot */
    case 14: state(ECO_AUTO_HOLD,1,1);break;
    case 15: event(0,1u<<2,0);break;
    case 16: state(ECO_AUTO_MEMORY,1,1);render(3*R,1);state(ECO_AUTO_MEMORY,1,1);render(R,1);state(ECO_AUTO_HOLD,1,1);{
        EcoTargetView v=eco_target_view(&runtime.target);CHECK(v.fertility==saved.f&&v.sharing==saved.s&&v.pressure==saved.p);
        }render(R/2,1);event(BTN(BTN_HOME),0,0);break;
    case 17: state(ECO_AUTO_HOLD,0,1);CHECK(!eco_target_view(&runtime.target).running);render(R/2,0);event(BTN(BTN_PLAY),0,0);break;
    case 18: state(ECO_AUTO_HOLD,0,1);render(R/2,0);longjmp(done,1);
    default: CHECK(0);
    }
}
static void run(unsigned p,unsigned repeat) {
    memset(&runtime,0,sizeof runtime);memset(&panel,0,sizeof panel);
    event(0,0,0);preset=p;compare=repeat;part=repeat?257:128;
    poll=pos=sounding=0;hash=2166136261u;
    if(!setjmp(done))app_main();
    printf("regime=%u partition=%u polls=%u frames=%u sounding=%u trace=%08x\n",p,part,poll,pos,sounding,hash);
}
int main(void) {
    for(unsigned p=0;p<3;++p) {run(p,0);run(p,1);}
    printf("PASS %llu exact stereo comparisons; full Score, Arc, memory and HOME\n",compared);
    return 0;
}
