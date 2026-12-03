/* Actual engine oscillator-cycle, lifecycle and bounded output witness. */
#include "ecophon.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
int main(void){
    for(unsigned species=0;species<2;++species){
        Eco e;eco_reset(&e,1,0);memset(e.a,0,sizeof e.a);eco_controls(&e,0,0,0,1);
        EcoAgent *a=&e.a[0];a->alive=1;a->species=(uint8_t)species;a->energy=3000;a->envelope=3000;a->inc=65536;
        int16_t pcm[256];int64_t sum=0;int lo=32767,hi=-32768;
        for(unsigned b=0;b<256;++b){eco_render(&e,pcm,256);for(unsigned i=0;i<256;++i){int x=pcm[i];sum+=x;if(x<lo)lo=x;if(x>hi)hi=x;}}
        assert(a->phase==0 && a->envelope==3000);
        assert(lo>=-3000&&hi<=3000);
        printf("species=%u cycle_sum=%lld min=%d max=%d\n",species,(long long)sum,lo,hi);
        eco_mute(&e,1);eco_render(&e,pcm,256);for(unsigned i=0;i<256;++i)assert(pcm[i]==0);
    }
    /* Preserve deterministic block partition and bound simultaneous agents. */
    for(unsigned seed=1;seed<=5;++seed)for(unsigned preset=0;preset<3;++preset){
        Eco a,b;eco_reset(&a,seed,preset);eco_reset(&b,seed,preset);int16_t x[240],y[240];uint32_t hash=2166136261u;int peak=0;
        for(unsigned n=0;n<1500;++n){if(n==500||n==1000){unsigned f=n==500?0:255,p=n==500?255:0;eco_controls(&a,f,180,p,0);eco_controls(&b,f,180,p,0);}
            eco_render(&a,x,240);eco_render(&b,y,37);eco_render(&b,y+37,203);assert(!memcmp(x,y,sizeof x));assert(!memcmp(&a,&b,sizeof a));
            for(unsigned i=0;i<240;++i){int s=x[i];if(s<0)s=-s;if(s>peak)peak=s;assert(s<=24000);hash=(hash^(uint16_t)x[i])*16777619u;}
        }
        /* state has fixed-width members; compare semantic fields explicitly across builds */
        printf("seed=%u preset=%u state=%u/%u/%u/%u/%u/%u/%u/%u pcm_hash=%08x peak=%d\n",seed,preset,a.ticks,a.rng,a.births,a.deaths,a.gifts,a.moves,a.consumed,a.countdown,hash,peak);
    }
    return 0;
}
