#include "orbit_m2.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    Orbit2 a,b;int16_t x[240],y[240];
    orbit2_reset(&a,2);orbit2_note(&a,51,127);b=a;
    for(unsigned k=0;k<1000;++k){
        orbit2_render(&a,x,240);
        for(unsigned j=0;j<240;j+=3)orbit2_render(&b,y+j,3);
        assert(!memcmp(x,y,sizeof(x)));assert(!memcmp(&a,&b,sizeof(a)));
    }
    assert(!orbit2_recall(&a,1));orbit2_record(&a);
    for(unsigned k=0;k<70;++k)orbit2_render(&a,x,240);
    assert(a.memory_count==32&&!a.recording);b=a;assert(orbit2_recall(&b,1));
    for(unsigned k=0;k<100;++k){orbit2_render(&a,x,240);orbit2_render(&b,y,240);}
    assert(memcmp(a.orbit,b.orbit,sizeof(a.orbit)));
    orbit2_freeze(&a,1);b=a;orbit2_render(&a,x,240);assert(!memcmp(a.orbit,b.orbit,sizeof(a.orbit)));
    orbit2_panic(&a);
    for(unsigned k=0;k<1000;++k){orbit2_render(&a,x,240);for(unsigned j=0;j<240;++j)assert(x[j]==0);}
    orbit2_reset(&a,0);orbit2_note(&a,48,100);b=a;orbit2_controls(&b,0,127,127);unsigned differences=0;
    for(unsigned k=0;k<500;++k){orbit2_render(&a,x,240);orbit2_render(&b,y,240);for(unsigned j=0;j<240;++j)differences+=x[j]!=y[j];}
    assert(differences>100000);assert(memcmp(a.orbit,b.orbit,sizeof(a.orbit)));
    unsigned peak=0;uint32_t hashes[6];
    for(unsigned scene=0;scene<6;++scene){
        orbit2_reset(&a,scene);orbit2_note(&a,84,127);uint32_t h=2166136261u;
        for(unsigned k=0;k<12000;++k){
            if(k%37==0)orbit2_perturb(&a,k%128);
            if(k%127==0)orbit2_controls(&a,k&127,(k*11)&127,(k*29)&127);
            orbit2_render(&a,x,240);
            for(unsigned j=0;j<240;++j){unsigned v=(unsigned)(x[j]<0?-x[j]:x[j]);assert(v<=24000);if(v>peak)peak=v;h^=(uint16_t)x[j];h*=16777619u;}
            for(unsigned j=0;j<4;++j)assert(a.velocity[j]>=-768&&a.velocity[j]<=768&&a.envelope[j]<=16384);
        }
        assert(a.collisions&&a.revolutions);hashes[scene]=h;for(unsigned j=0;j<scene;++j)assert(hashes[j]!=h);
        printf("scene=%u hash=%08x collisions=%u captures=%u revolutions=%u\n",scene,h,a.collisions,a.captures,a.revolutions);
    }
    printf("ORBIT2_PASS state=%zu peak=%u 720s-stress partition/panic/memory\n",sizeof(a),peak);return 0;
}
