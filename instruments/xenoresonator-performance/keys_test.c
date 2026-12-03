#include "resonant_keys.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    XenoKeys k;int16_t a[257],b[257];
    for(unsigned count=1;count<=4;count++){
        assert(xk_reset(&k,42,2,count));assert(xk_prepare(&k,-1,7,0,80,0));
        for(unsigned j=0;j<count;j++)assert(xk_on(&k,48+j,90));
        for(unsigned j=0;j<count;j++)assert(xk_find(&k,48+j)==(int)j);
        assert(xk_on(&k,60,90));assert(xk_find(&k,48)==-1&&xk_find(&k,60)==0);
        assert(xk_off(&k,48));assert(k.state[0]==XK_HELD);
        assert(xk_on(&k,60,100));assert(xk_find(&k,60)==0);
        assert(xk_pedal(&k,1)&&xk_off(&k,60));assert(k.state[0]==XK_PEDAL&&k.ensemble.voice[0].prepared.core.held);
        assert(xk_render(&k,a,257));assert(xk_pedal(&k,0));assert(k.state[0]==XK_RELEASED&&!k.ensemble.voice[0].prepared.core.held);
        assert(xk_on(&k,64,100)&&xk_find(&k,64)==0);
        assert(xk_on(&k,64,0)&&k.state[0]==XK_RELEASED);
        assert(!xk_on(&k,35,100)&&!xk_on(&k,84,128)&&!xk_pedal(&k,2)&&!xk_prepare(&k,0,1,60,100,0));
        assert(xk_panic(&k)&&xk_render(&k,a,257));for(unsigned j=0;j<257;j++)assert(a[j]==0);
        for(unsigned j=0;j<count;j++)assert(k.state[j]==XK_IDLE&&k.order[j]==j);
    }
    /* Pedal voices are stolen before physically held keys. */
    assert(xk_reset(&k,42,2,4));for(unsigned j=0;j<4;j++)assert(xk_on(&k,48+j,100));
    assert(xk_pedal(&k,1)&&xk_off(&k,51)&&xk_on(&k,72,100));assert(xk_find(&k,72)==3&&xk_find(&k,48)==0);
    /* No-allocation control matches explicit-slot predecessor sample for sample. */
    assert(xk_reset(&k,42,2,4));XenoEnsemble e;assert(xeno_ensemble_reset(&e,42,2,4));
    for(unsigned j=0;j<4;j++){
        assert(xk_prepare(&k,(int)j,7,0,90,0)&&xeno_ensemble_event(&e,(int)j,7,0,90,0));
        assert(xk_on(&k,48+j*4,100)&&xeno_ensemble_event(&e,(int)j,1,48+(int)j*4,100,0));
    }
    for(unsigned j=0;j<256;j++){assert(xk_render(&k,a,257)&&xeno_ensemble_render(&e,b,257));assert(!memcmp(a,b,sizeof a));}
    printf("KEYS PASS: capacity, steal priority, stale release, repeated key, pedal, panic, exact predecessor PCM; state=%zu\n",sizeof k);
}
