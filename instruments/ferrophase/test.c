#include "ferrophase.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
static int16_t pcm[24000], split[24000];
static uint32_t hash(const int16_t *p,size_t n) {
    uint32_t h=2166136261u;
    for(size_t i=0;i<n;++i){h^=(uint16_t)p[i];h*=16777619u;}return h;
}
static void run(Ferro *s,unsigned seconds) {
    for(unsigned i=0;i<seconds;++i)ferro_render(s,pcm,24000);
}
int main(void) {
    Ferro a,b;uint32_t signatures[FERRO_SCENES];
    for(unsigned scene=0;scene<FERRO_SCENES;++scene) {
        ferro_reset(&a,0xfee1dead,scene);ferro_note_on(&a,48,100);b=a;
        ferro_render(&a,pcm,24000);
        size_t pos=0;while(pos<24000u){size_t n=(pos*17u+37u)%511u+1u;if(n>24000u-pos)n=24000u-pos;ferro_render(&b,split+pos,n);pos+=n;}
        assert(memcmp(pcm,split,sizeof pcm)==0);assert(memcmp(&a,&b,sizeof a)==0);
        signatures[scene]=hash(pcm,24000);
        int peak=0;uint64_t square=0;
        for(unsigned i=0;i<24000u;++i){int v=pcm[i];if(v<0)v=-v;if(v>peak)peak=v;square+=(uint64_t)((int32_t)pcm[i]*pcm[i]);}
        assert(peak>1000 && peak<20000);assert(square>24000u*100u*100u);
        for(unsigned j=0;j<scene;++j)assert(signatures[j]!=signatures[scene]);
        for(unsigned step=0;step<80u;++step) {
            ferro_controls(&a,step&1u?UINT_MAX:0u,step&2u?127u:0u,step&4u?127u:0u);
            ferro_scene(&a,(scene+step)%FERRO_SCENES);
            ferro_note_on(&a,step&1u?0u:UINT_MAX,step&2u?UINT_MAX:1u);
            ferro_render(&a,pcm,24000);
            for(unsigned i=0;i<FERRO_DOMAINS;++i) {
                assert(a.magnet[i]>=-30000 && a.magnet[i]<=30000);
                assert(a.energy[i]<=32767u && a.amplitude[i]<=32767u);
            }
            assert(a.clipped==0u);
        }
        ferro_panic(&a);ferro_render(&a,pcm,24000);
        for(unsigned i=0;i<24000u;++i)assert(pcm[i]==0);
        assert(!a.held && a.muted);
        printf("scene %u hash %08x peak %d state %zu bytes\n",scene,signatures[scene],peak,sizeof a);
    }
    ferro_reset(&a,99,0);ferro_controls(&a,127,127,0);ferro_note_on(&a,48,1);
    run(&a,3);ferro_note_off(&a,48);run(&a,2);assert(ferro_alignment(&a)>29000);
    ferro_controls(&a,64,127,0);run(&a,3);assert(ferro_alignment(&a)>29000);
    ferro_controls(&a,0,127,0);run(&a,3);assert(ferro_alignment(&a)<-29000);
    ferro_note_on(&a,48,100);ferro_note_off(&a,60);assert(a.held);
    ferro_freeze(&a,1);int32_t alignment=ferro_alignment(&a);uint32_t driver=a.driver;
    run(&a,2);assert(alignment==ferro_alignment(&a) && driver==a.driver);
    ferro_note_off(&a,48);assert(!a.held);
    ferro_panic(&a);ferro_note_on(&a,48,100);run(&a,1);
    uint64_t energy=0;for(unsigned i=0;i<24000u;++i)energy+=(uint64_t)((int32_t)pcm[i]*pcm[i]);assert(energy>0);
    ferro_controls(&a,UINT_MAX,UINT_MAX,UINT_MAX);assert(a.target[0]==127u && a.target[1]==127u && a.target[2]==127u);
    unsigned old=a.scene;ferro_scene(&a,UINT_MAX);assert(a.scene==old);
    ferro_render(&a,NULL,0);
    puts("FERROPHASE PASS: partition, scenes, ranges, bounded stress, hysteresis, freeze, note ownership, panic");
    return 0;
}
