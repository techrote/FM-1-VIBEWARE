/* QA #7: independent host co-residency and lifecycle witness.
 * No production changes, shared transport, device telemetry or FM-1 polyphony claim. */
#include "instruments/xenoresonator/xeno.h"
#include "instruments/chronomorph/chrono.h"
#include "instruments/ecophon/ecophon.h"
#include "companion/grimoire/session.h"
#include "instruments/voxform/voxform.h"
#include "instruments/glossolalia/gloss.h"
#include "instruments/tts_population/population.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
enum { N=8, B=120, F=240, RESTART=85 };
static const char *names[N]={"xenoresonator","chronomorph","ecophon","grimoire","voxform","glossolalia","chimeravox","semantic-herald"};
typedef struct {
    Xeno x; cm_state cm; Eco eco; OrbitSession orbit;
    uint32_t generation;
    vf_synth vf,gl; Chimera cv,herald; ShContext sh;
} Bank;
static Bank solo, mixed;
static int16_t reference[N][B][F];
static void start(Bank *s,unsigned i,unsigned seed) {
    vf_plan p;
    CvControls c={57,100,128,128,35,180,50};
    gl_settings g={seed,112,16,57,18,170,80,1,0};
    ShEvent e={SH_VERSION,0,SH_SIGNAL,2,1,1,0};
    ShPolicy policy={SH_ABSTRACT,57,100,0,0};
    switch(i){
    case 0: xeno_reset(&s->x,seed,0);xeno_strike(&s->x,57,100);break;
    case 1: cm_reset(&s->cm,seed,0);cm_start(&s->cm);break;
    case 2: eco_reset(&s->eco,seed,0);break;
    case 3:
        if(!s->generation)os_init(&s->orbit);
        s->generation=os_connect(&s->orbit,ORBIT_VERSION);
        assert(s->generation);
        assert(os_event(&s->orbit,s->generation,ORBIT_XY,60,90));
        assert(os_event(&s->orbit,s->generation,ORBIT_GATE,1,0));break;
    case 4:
        vf_init(&s->vf,VF_RATE,seed);
        assert(vf_plan_text(&p,"the machine has found its voice")==0);
        assert(vf_start(&s->vf,&p));break;
    case 5:
        vf_init(&s->gl,VF_RATE,seed);assert(gl_generate(&p,&g));
        assert(vf_start(&s->gl,&p));break;
    case 6:
        cv_init(&s->cv,seed);assert(cv_controls(&s->cv,c));
        assert(vf_plan_text(&p,"the voice changes shape")==0);assert(cv_start(&s->cv,&p));break;
    case 7:
        sh_init(&s->sh);cv_init(&s->herald,seed);
        assert(sh_plan(&s->sh,&e,&policy,&p,&c)==SH_PLANNED);
        assert(cv_controls(&s->herald,c));assert(cv_start(&s->herald,&p));
        assert(sh_plan(&s->sh,&e,&policy,&p,&c)==SH_REFUSED);break;
    default:assert(0);
    }
}
static void stop(Bank *s,unsigned i) {
    switch(i){
    case 0:xeno_panic(&s->x);break;
    case 1:cm_stop(&s->cm);break;
    case 2:eco_mute(&s->eco,1);break;
    case 3:os_disconnect(&s->orbit);assert(!os_event(&s->orbit,s->generation,ORBIT_GATE,1,0));break;
    case 4:vf_cancel(&s->vf);break;
    case 5:vf_cancel(&s->gl);break;
    case 6:cv_panic(&s->cv);break;
    case 7:cv_panic(&s->herald);break;
    }
}
static void block(Bank *s,unsigned i,unsigned b,int16_t *out) {
    unsigned seed=12345u+i*17u;
    if(b==0||b==RESTART){
        uint32_t old=s->generation;
        start(s,i,seed);
        if(i==3&&old)assert(!os_event(&s->orbit,old,ORBIT_GATE,0,0));
    }
    if(b==10){
        switch(i){
        case 0:xeno_controls(&s->x,90,4,100);xeno_strike(&s->x,64,110);break;
        case 1:assert(cm_controls(&s->cm,180,-24,20));break;
        case 2:eco_controls(&s->eco,240,30,80,0);break;
        case 3:assert(os_event(&s->orbit,s->generation,ORBIT_XY,100,20));break;
        case 4:assert(vf_set_controls(&s->vf,64,100,25,200,150,180));break;
        case 5:assert(vf_set_controls(&s->gl,52,100,0,100,180,160));break;
        case 6:case 7:{Chimera *v=i==6?&s->cv:&s->herald;CvControls c=v->controls;c.identity=230;assert(cv_controls(v,c));break;}
        }
    }
    if(b==20){
        if(i==1)assert(!cm_pattern(&s->cm,CM_LANES,4,3));
        if(i==3)assert(!os_event(&s->orbit,s->generation,ORBIT_XY,128,0));
        if(i==4)assert(!vf_set_controls(&s->vf,255,100,0,0,0,0));
        if(i==6){CvControls c=s->cv.controls;c.pitch=255;assert(!cv_controls(&s->cv,c));}
    }
    if(b==50+i)stop(s,i);
    switch(i){
    case 0:xeno_render(&s->x,out,F);break;
    case 1:cm_render(&s->cm,out,F);break;
    case 2:eco_render(&s->eco,out,F);break;
    case 3:os_render(&s->orbit,out,F);break;
    case 4:vf_render(&s->vf,out,F);break;
    case 5:vf_render(&s->gl,out,F);break;
    case 6:for(unsigned k=0;k<F;k++)out[k]=cv_next(&s->cv);break;
    case 7:for(unsigned k=0;k<F;k++)out[k]=cv_next(&s->herald);break;
    }
}
int main(void){
    for(unsigned i=0;i<N;i++)for(unsigned b=0;b<B;b++)block(&solo,i,b,reference[i][b]);
    for(unsigned arm=0;arm<2;arm++){
        memset(&mixed,0,sizeof mixed);
        for(unsigned b=0;b<B;b++)for(unsigned j=0;j<N;j++){
            unsigned i=arm?N-1-j:j;
            int16_t guarded[F+2];guarded[0]=12345;guarded[F+1]=-12345;
            for(unsigned k=1;k<=F;k++)guarded[k]=23456;
            block(&mixed,i,b,guarded+1);
            assert(guarded[0]==12345&&guarded[F+1]==-12345);
            if(memcmp(guarded+1,reference[i][b],F*sizeof(int16_t))){
                fprintf(stderr,"PCM divergence: %s block=%u arm=%u\n",names[i],b,arm);return 1;
            }
        }
    }
    for(unsigned i=0;i<N;i++){
        unsigned before=0,after=0,silent=0;
        uint64_t hash=1469598103934665603ull;
        for(unsigned b=0;b<B;b++)for(unsigned k=0;k<F;k++){
            int16_t v=reference[i][b][k];
            before+=(b<50+i&&v!=0);after+=(b>=RESTART&&v!=0);
            if(b>=51+i&&b<RESTART){assert(v==0);silent++;}
            hash^=(uint16_t)v;hash*=1099511628211ull;
        }
        assert(before>64&&after>64&&silent);
        printf("%s active=%u restart=%u silent=%u hash=%016llx\n",names[i],before,after,silent,(unsigned long long)hash);
    }
    puts("CUMULATIVE_HOST_ISOLATION_PASS instruments=8 compared_blocks=1920 compared_samples=460800 orders=2");
    return 0;
}
