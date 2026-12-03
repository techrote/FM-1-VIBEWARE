#include "graph.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static void prep(XenoGraph *g){
    assert(xg_reset(g,123,2,4));
    for(int i=0;i<4;i++){
        assert(xb_prepare(&g->bridge,i,0,127,0,127));
        assert(xb_prepare(&g->bridge,i,7,0,127,0));
        assert(xb_on(&g->bridge,(unsigned)(43+i*7),127));
    }
}
int main(void){
    XenoGraph a,b; int16_t x[1024],y[1024];
    prep(&a);b=a;
    assert(xg_pair(&a,0,1,127));
    assert(!xg_pair(&a,1,0,127)&&!xg_pair(&a,0,4,1)&&!xg_pair(&a,0,1,128));
    assert(xg_render(&a,x,1024)&&xg_render(&b,y,1024));
    assert(memcmp(x,y,sizeof x));
    for(int i=2;i<4;i++) assert(!memcmp(&a.bridge.keys.ensemble.voice[i],&b.bridge.keys.ensemble.voice[i],sizeof(XenoContact)));
    for(int i=0;i<2;i++) assert(memcmp(&a.bridge.keys.ensemble.voice[i],&b.bridge.keys.ensemble.voice[i],sizeof(XenoContact)));
    prep(&a);b=a;assert(xg_uniform(&a,127));assert(xb_set(&b.bridge,1,127));
    for(unsigned i=0;i<120;i++){
        if(i==50){assert(xb_off(&a.bridge,43));assert(xb_off(&b.bridge,43));}
        assert(xg_render(&a,x,1024));assert(xb_render(&b.bridge,y,1024));assert(!memcmp(x,y,sizeof x));
    }
    prep(&a);b=a;assert(xg_pair(&a,0,3,127)&&xg_pair(&b,0,3,127));
    for(unsigned i=0;i<120;i++){
        assert(xg_render(&a,x,1024));for(unsigned j=0;j<1024;j++)assert(xg_render(&b,y+j,1));assert(!memcmp(x,y,sizeof x));
    }
    assert(xb_panic(&a.bridge));assert(xg_render(&a,x,1024));for(unsigned j=0;j<1024;j++)assert(x[j]==0);
    printf("PASS pair isolation, uniform equivalence, 122880-frame partition invariance, panic; graph=%zu baseline=%zu\n",sizeof a,sizeof a.bridge);
}
