#include "resonant_ensemble.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
static void config(XenoEnsemble *s,unsigned n){
    memset(s,0,sizeof *s);assert(xeno_ensemble_reset(s,42,2,n));
    assert(xeno_ensemble_event(s,-1,0,84,0,72));
    assert(xeno_ensemble_event(s,-1,4,7,0,0));
    assert(xeno_ensemble_event(s,-1,7,0,64,0));
    assert(xeno_ensemble_event(s,-1,7,1,64,0));
    for(unsigned i=0;i<n;i++)assert(xeno_ensemble_event(s,(int)i,1,48+(int)i*4,100,0));
}
int main(void){
    XenoEnsemble s,old; int16_t mix[256];
    config(&s,4); assert(xeno_ensemble_render(&s,mix,256));
    old=s; assert(!xeno_ensemble_event(&s,-1,1,48,100,0));assert(!xeno_ensemble_event(&s,4,2,0,0,0));
    assert(!xeno_ensemble_event(&s,-1,7,0,128,0));assert(!xeno_ensemble_reset(&s,1,0,5));
    assert(memcmp(&old,&s,sizeof s)==0);
    assert(xeno_ensemble_event(&s,1,2,0,0,0));assert(!s.voice[1].prepared.core.held);
    for(unsigned i=0;i<4;i++)if(i!=1)assert(!memcmp(&s.voice[i],&old.voice[i],sizeof(XenoContact)));
    assert(xeno_ensemble_event(&s,0,6,0,0,0));assert(xeno_ensemble_render(&s,mix,256));
    int nonzero=0;for(unsigned i=0;i<256;i++)nonzero+=mix[i]!=0;assert(nonzero>0);
    assert(xeno_ensemble_event(&s,-1,6,0,0,0));assert(xeno_ensemble_render(&s,mix,256));
    for(unsigned i=0;i<256;i++)assert(mix[i]==0);
    printf("lifecycle PASS; ensemble=%zu bytes; contact=%zu bytes; per-call scratch arrays=768 bytes\n",sizeof s,sizeof(XenoContact));
    for(unsigned n=1;n<=4;n*=4){
        config(&s,n); clock_t start=clock();uint32_t checksum=0;
        for(unsigned block=0;block<3750;block++){
            if(block%100==0){unsigned material=(block/100)%4;assert(xeno_ensemble_event(&s,-1,3,(int)material,0,0));}
            assert(xeno_ensemble_render(&s,mix,256));
            for(unsigned i=0;i<256;i++)checksum=checksum*33u+(uint16_t)mix[i];
        }
        printf("voices=%u frames=960000 cpu_s=%.6f checksum=%08x\n",n,(double)(clock()-start)/CLOCKS_PER_SEC,checksum);
    }
    return 0;
}
