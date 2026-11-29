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
#define B(k) (1u<<BTN_##k)
#define K(k) (1u<<(k))
#define N 22050u
#define MAX 24u
static int32_t pcm[MAX][2*N];
static jmp_buf done;
static unsigned poll,compare,frames,slotmask,mode,playing;
static void inputs(unsigned buttons,unsigned keys,unsigned edges) {
    mock_buttons=buttons;fm1_in.notes=keys;mock_edges=edges;
}
static void boundary(void) {
    int32_t b[2*N]={0};
    app_audio(b,N);
    EcoTargetView v=eco_target_view(&runtime.target);
    CHECK(v.playing==playing && v.mode==mode);
    CHECK(eco_target_memory_view(&runtime.target).valid==slotmask);
    unsigned nz=0;
    for(unsigned i=0;i<N;i++){CHECK(b[2*i]==b[2*i+1]);nz+=b[2*i]!=0;}
    CHECK(playing ? nz>0 : nz==0);
    if(compare){CHECK(!memcmp(b,pcm[poll],sizeof b));frames+=N;}
    else memcpy(pcm[poll],b,sizeof b);
}
static void platform_poll(void) {
    CHECK(poll<MAX);
    boundary();inputs(0,0,0);
    switch(poll++) {
    case 0: inputs(B(EDIT),0,0);break;
    case 1: if(compare)inputs(0,K(9),0);break; /* high held key */
    case 2: if(compare)inputs(0,K(9)|K(0),0);break; /* held high + fresh save */
    case 3: if(compare)inputs(0,K(0),0);break; /* held save cannot re-trigger */
    case 4: break; /* release */
    case 5: if(compare)inputs(0,K(9),K(1));break; /* held + released edge */
    case 6: if(compare)inputs(0,0,K(0)|K(1));break; /* two released edges */
    case 7: inputs(0,0,K(0));slotmask=1;break; /* valid solitary latched save */
    case 8: inputs(B(EDIT)|B(PLAY),K(24),0);playing=1;break;
    case 9: inputs(B(EDIT),0,0);break;
    case 10: if(compare)inputs(0,K(9),0);break;
    case 11: if(compare)inputs(0,K(9)|K(2),0);break; /* held + valid-slot recall */
    case 12: if(compare)inputs(0,K(2),0);break;
    case 13: break;
    case 14: if(compare)inputs(0,0,K(1)|K(2));break; /* simultaneous capture/recall */
    case 15: inputs(B(HOME),compare?K(0)|K(1):0,0);playing=0;break;
    case 16: inputs(B(PLAY),0,0);break; /* stale PLAY after HOME */
    case 17: CHECK(!eco_target_view(&runtime.target).running);longjmp(done,1);
    default: CHECK(0);
    }
}
static void run(unsigned replay) {
    memset(&runtime,0,sizeof runtime);memset(&panel,0,sizeof panel);
    inputs(0,0,0);locked=poll=slotmask=playing=0;mode=ECO_AUTO_HOLD;compare=replay;
    if(!setjmp(done))app_main();
}
int main(void) {
    run(0);run(1);
    printf("PASS %u exact stereo frames; held/fresh/latched ambiguity, valid save, HOME and stale PLAY\n",frames);
    return 0;
}
