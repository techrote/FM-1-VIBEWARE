/* Ecophon: Resource Constellation, native actual-core performance. */
#include "resource_route.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define BLOCK 2400u
#define BLOCKS 200u
#define CHECK(x) do { if(!(x)){fprintf(stderr,"failed line %d\n",__LINE__);exit(1);} } while(0)
static unsigned sum(const Eco *e){unsigned s=0;for(unsigned p=0;p<ECO_PATCHES;++p)s+=e->resource[p];return s;}
static void le(FILE *f,uint32_t x,unsigned n){while(n--){CHECK(fputc((int)(x&255u),f)!=EOF);x>>=8;}}
static void tag(FILE *f,const char *s){CHECK(fwrite(s,1,4,f)==4);}
static void header(FILE *f){unsigned bytes=(BLOCKS+1)*BLOCK*2;tag(f,"RIFF");le(f,36+bytes,4);tag(f,"WAVE");tag(f,"fmt ");le(f,16,4);le(f,1,2);le(f,1,2);le(f,ECO_RATE,4);le(f,ECO_RATE*2,4);le(f,2,2);le(f,16,2);tag(f,"data");le(f,bytes,4);}
static void test(void){
    const unsigned vals[]={0,1,2,3,127,2048,4095,4096};
    unsigned cases=0;
    for(unsigned a=0;a<8;++a)for(unsigned b=0;b<8;++b)for(unsigned c=0;c<8;++c)for(unsigned d=0;d<8;++d)
    for(unsigned p=0;p<ECO_PATCHES;++p)for(unsigned k=0;k<8;++k){
        Eco e;eco_reset(&e,7,1);e.resource[0]=(uint16_t)vals[a];e.resource[1]=(uint16_t)vals[b];e.resource[2]=(uint16_t)vals[c];e.resource[3]=(uint16_t)vals[d];
        Eco before=e;unsigned total=sum(&e), donor=total-e.resource[p],room=ECO_CAP-e.resource[p];
        unsigned want=vals[k];if(want>donor)want=donor;if(want>room)want=room;
        CHECK(eco_resource_route(&e,p,vals[k])==want);CHECK(sum(&e)==total);CHECK(e.resource[p]==before.resource[p]+want);
        for(unsigned j=0;j<ECO_PATCHES;++j){CHECK(e.resource[j]<=ECO_CAP);if(j!=p)CHECK(e.resource[j]<=before.resource[j]);}
        memcpy(e.resource,before.resource,sizeof e.resource);CHECK(memcmp(&e,&before,sizeof e)==0);++cases;
    }
    Eco e;eco_reset(&e,9,0);Eco before=e;CHECK(!eco_resource_route(&e,4,1));CHECK(!eco_resource_route(&e,0,ECO_CAP+1));CHECK(!eco_resource_route(NULL,0,1));CHECK(!memcmp(&e,&before,sizeof e));
    eco_mute(&e,1);before=e;CHECK(!eco_resource_route(&e,0,100));CHECK(!memcmp(&e,&before,sizeof e));
    eco_mute(&e,0);eco_controls(&e,180,200,40,1);before=e;CHECK(!eco_resource_route(&e,0,100));CHECK(!memcmp(&e,&before,sizeof e));
    fprintf(stderr,"resource route invariants: %u cases PASS\n",cases);
}
static void performance(unsigned seed,unsigned preset,unsigned arm,const char *path){
    Eco e,other;eco_reset(&e,seed,preset);other=e;
    FILE *f=fopen(path,"wbx");CHECK(f);header(f);int16_t pcm[BLOCK],cmp[BLOCK];
    unsigned peak=0,moved=0,fixed=0,rotating=0,live=0;uint64_t energy=0;
    for(unsigned b=0;b<BLOCKS;++b){
        /* Common 2-second prelude. A spatial beacon walks every 3 seconds;
         * static control uses patch zero; no-gesture control moves nothing. */
        unsigned p=arm==2?((b<20?0:b-20)/30)%ECO_PATCHES:0;
        if(b>=20 && b<180 && arm){
            unsigned total=sum(&e),n=eco_resource_route(&e,p,240);
            CHECK(sum(&e)==total);CHECK(eco_resource_route(&other,p,240)==n);moved+=n;
        }
        eco_render(&e,pcm,BLOCK);
        for(unsigned i=0;i<BLOCK;){unsigned n=BLOCK-i<137?BLOCK-i:137;eco_render(&other,cmp+i,n);i+=n;}
        CHECK(!memcmp(pcm,cmp,sizeof pcm));CHECK(!memcmp(&e,&other,sizeof e));
        if(b>=20 && b<180) for(unsigned i=0;i<ECO_AGENTS;++i)if(e.a[i].alive){++live;if(e.a[i].patch==0)++fixed;if(e.a[i].patch==((b-20)/30)%ECO_PATCHES)++rotating;}
        for(unsigned i=0;i<BLOCK;++i){int32_t v=pcm[i];unsigned m=(unsigned)(v<0?-v:v);if(m>peak)peak=m;energy+=(uint64_t)(v*v);le(f,(uint16_t)v,2);}
    }
    unsigned migrations=e.moves,births=e.births,deaths=e.deaths;
    eco_mute(&e,1);eco_render(&e,pcm,BLOCK);for(unsigned i=0;i<BLOCK;++i){CHECK(pcm[i]==0);le(f,0,2);}CHECK(fclose(f)==0);
    CHECK(peak>0 && peak<32767);printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%llu\n",seed,preset,arm,moved,migrations,births,deaths,fixed,rotating,live,peak,(unsigned long long)energy);
}
int main(int argc,char **argv){
    test();if(argc==1)return 0;CHECK(argc==2);unsigned seeds[]={7,42,57};
    puts("seed,preset,arm,moved,migrations,births,deaths,fixed_target_samples,rotating_target_samples,live_samples,peak,energy");
    for(unsigned s=0;s<3;++s)for(unsigned p=0;p<3;++p)for(unsigned a=0;a<3;++a){char path[1024];int n=snprintf(path,sizeof path,"%s/s%u-p%u-a%u.wav",argv[1],seeds[s],p,a);CHECK(n>0 && (size_t)n<sizeof path);performance(seeds[s],p,a,path);}
    return 0;
}
