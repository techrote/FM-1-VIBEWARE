#include "patch_choir.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifndef ECO_SINGLE_PASS_CHOIR
#error Enable ECO_SINGLE_PASS_CHOIR for this comparison
#endif
/* Frozen CYBER104 projection, using the same mono core as the candidate. */
static void reference(EcoChoir *c,int16_t *out,size_t frames){
    static const int patch_pan[ECO_PATCHES]={-128,-43,43,128};
    for(size_t n=0;n<frames;++n){
        int16_t mono;et_render(&c->tending,&mono,1);int32_t side=0;
        for(unsigned i=0;i<ECO_AGENTS;++i){
            const EcoAgent *a=&c->tending.core.a[i];
            int target=patch_pan[a->patch]*(int)c->width/256;
            int p=c->pan[i];p+=(target>p)-(target<p);c->pan[i]=(int16_t)p;
            side+=choir_voice(a)*p/256;
        }
        int32_t left=(int32_t)mono/2-side;
        if(c->tending.core.muted)left=0;
        out[2*n]=(int16_t)left;out[2*n+1]=(int16_t)((int32_t)mono-left);
    }
}
static const EcoTendingRequest q={230,180,40,8,100,0};
static void compare(void){
    for(unsigned preset=0;preset<3;++preset)for(unsigned seed=1;seed<=4;++seed){
        EcoChoir a,b;assert(choir_reset(&a,seed,preset,q,256));assert(choir_reset(&b,seed,preset,q,256));
        for(unsigned k=0;k<1000;++k){
            unsigned n=1+(k*73u)%257u,w=(k*37u)%257u;
            if(k%13==0){assert(choir_width(&a,w));assert(choir_width(&b,w));}
            if(k%47==0){unsigned m=k/47%2;et_mute(&a.tending,m);et_mute(&b.tending,m);}
            if(k%31==0){EcoTendingRequest x={k%256,(k*7)%256,(k*11)%256,k%9,k%101,k%2};assert(et_offer(&a.tending,x));assert(et_offer(&b.tending,x));}
            if(k==500){assert(choir_reset(&a,seed+1,preset,q,w));assert(choir_reset(&b,seed+1,preset,q,w));}
            int16_t x[514],y[514];choir_render(&a,x,n);reference(&b,y,n);
            assert(!memcmp(x,y,n*2*sizeof *x));assert(!memcmp(a.pan,b.pan,sizeof a.pan));
            assert(!memcmp(&a.tending.core,&b.tending.core,sizeof a.tending.core));
            assert(a.tending.remaining==b.tending.remaining);
        }
    }
    puts("PASS 12 paired variable-width/control/mute/reset lifecycle cases");
}
static void bench(void){
    for(unsigned run=0;run<15;++run){
        EcoChoir c;assert(choir_reset(&c,991,1,q,256));int16_t buf[4800];long long sum=0;clock_t t=clock();
        unsigned mode=run%3;
        for(unsigned b=0;b<3000;++b){if(mode==0)et_render(&c.tending,buf,2400);else if(mode==1)reference(&c,buf,2400);else choir_render(&c,buf,2400);sum+=buf[0];}
        printf("%s %.6f %lld\n",mode==0?"mono":mode==1?"reference":"single",(double)(clock()-t)/CLOCKS_PER_SEC,sum);
    }
}
int main(int argc,char **argv){(void)argv;if(argc==1)compare();else bench();return 0;}
