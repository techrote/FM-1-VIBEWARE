#include "resonant_bridge.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void setup(XenoBridge *s,unsigned count,unsigned smooth,unsigned bridge){
    assert(xb_reset(s,42,2,count)&&xb_set(s,smooth,bridge));
    assert(xb_prepare(s,-1,7,0,100,0)&&xb_prepare(s,-1,7,1,90,0));
    for(unsigned i=0;i<count;i++)assert(xb_on(s,48+i*4,100));
}
static uint64_t energy(int32_t a,int32_t b){return (uint64_t)((int64_t)a*a)+(uint64_t)((int64_t)b*b);}
int main(void){
    XenoBridge a,b;int16_t u[257],v[257];unsigned max_dry=0,max_smooth=0,changes=0;
    for(unsigned count=1;count<=4;count++){
        setup(&a,count,0,0);XenoKeys ref=a.keys;
        for(unsigned i=0;i<40;i++){
            assert(xb_render(&a,u,257)&&xk_render(&ref,v,257));assert(!memcmp(u,v,sizeof u));
            if(i%3==0){assert(xb_on(&a,60+i%24,100)&&xk_on(&ref,60+i%24,100));}
        }
        setup(&a,count,1,127);b=a;
        for(unsigned i=0;i<100;i++){
            assert(xb_render(&a,u,257));for(unsigned j=0;j<257;j++)assert(xb_render(&b,&v[j],1));assert(!memcmp(u,v,sizeof u));
            if(i%2==0){assert(xb_on(&a,60+i%24,120)&&xb_on(&b,60+i%24,120));}
            if(i%7==0){assert(xb_pedal(&a,i%2)&&xb_pedal(&b,i%2));}
        }
        assert(xb_panic(&a)&&xb_render(&a,u,257));for(unsigned i=0;i<257;i++)assert(!u[i]);
    }
    /* Single-slot steals, including interrupted fades: exact previous sample at the replacement edge. */
    setup(&a,1,0,0);setup(&b,1,1,0);
    for(unsigned i=0;i<100;i++){
        unsigned n=i%3==0?7:257;
        assert(xb_render(&a,u,n)&&xb_render(&b,v,n));int16_t olda=u[n-1],oldb=v[n-1];
        unsigned note=60+i%24;assert(xb_on(&a,note,127)&&xb_on(&b,note,127));
        assert(xb_render(&a,u,1)&&xb_render(&b,v,1));
        unsigned da=(unsigned)(u[0]>olda?u[0]-olda:olda-u[0]),db=(unsigned)(v[0]>oldb?v[0]-oldb:oldb-v[0]);
        if(da>max_dry)max_dry=da;
        if(db>max_smooth)max_smooth=db;
        assert(!db);if(da)changes++;
    }
    assert(changes>90&&max_dry>0);
    /* Bridge transfers existing secondary modal motion, leaves primary and idle untouched. */
    assert(xb_reset(&a,42,2,4)&&xb_set(&a,1,127));assert(xb_on(&a,48,100)&&xb_on(&a,55,100));
    Xeno *x=&a.keys.ensemble.voice[0].prepared.core,*y=&a.keys.ensemble.voice[1].prepared.core;
    x->re[3]=10000;y->re[3]=0;x->re[0]=1234;
    xb_couple(&a);assert(x->re[3]<10000&&y->re[3]>0&&x->re[0]==1234);
    assert(!a.keys.ensemble.voice[2].prepared.core.re[3]);
    assert(energy(x->re[3],y->re[3])<=energy(10000,0));
    for(int f=0;f<2;f++)for(int g=0;g<2;g++)for(int i=-65535;i<=65535;i+=21845)for(int j=-65535;j<=65535;j+=21845){
        int32_t p=i,q=j;int16_t pf=0,qf=0;xb_exchange(&p,&pf,f,&q,&qf,g,2032);
        assert(p>=-65535&&p<=65535&&q>=-65535&&q<=65535);
        assert(energy(p*256+pf,q*256+qf)<=energy(i*256,j*256));
    }
    assert(!xb_set(&a,2,0)&&!xb_set(&a,1,128)&&!xb_on(&a,35,100));
    printf("BRIDGE PASS state=%zu steal_edges=%u max_hard=%u max_smooth=%u\n",sizeof a,changes,max_dry,max_smooth);
}
