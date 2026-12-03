#include "patch_choir.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void le(FILE *f,uint32_t x,unsigned n){while(n--){assert(fputc((int)(x&255u),f)!=EOF);x>>=8;}}
static void tag(FILE *f,const char *s){assert(fwrite(s,1,4,f)==4);}
static void header(FILE *f,unsigned frames){tag(f,"RIFF");le(f,36+frames*4,4);tag(f,"WAVE");tag(f,"fmt ");le(f,16,4);le(f,1,2);le(f,2,2);le(f,ECO_RATE,4);le(f,ECO_RATE*4,4);le(f,4,2);le(f,16,2);tag(f,"data");le(f,frames*4,4);}
static EcoTendingRequest scene(unsigned b){
    const EcoTendingRequest q[]={{95,65,130,5,100,0},{30,25,210,3,100,0},{145,150,85,7,100,0},{180,90,115,4,100,1}};
    EcoTendingRequest r=q[b/120>3?3:b/120];
    if(b>=180&&b<300){r.target=8;r.fertility=230;r.pressure=40;r.sharing=180;}
    if(b>=300&&b<360){r.target=2;r.contraction=1;r.fertility=30;r.pressure=220;}
    return r;
}
static void exercise(void){
    for(unsigned preset=0;preset<3;++preset)for(unsigned seed=1;seed<=4;++seed){
        EcoChoir c;EcoTending ref;EcoTendingRequest q=scene(0);
        assert(choir_reset(&c,seed,preset,q,256));assert(et_reset(&ref,seed,preset,q));
        for(unsigned n=0;n<48000;++n){
            if(n==12000)assert(choir_width(&c,0));
            if(n==24000)assert(choir_width(&c,256));
            if(n==36000){et_mute(&c.tending,1);et_mute(&ref,1);}
            if(n==40000){et_mute(&c.tending,0);et_mute(&ref,0);}
            int16_t pair[2],mono,old[ECO_AGENTS];memcpy(old,c.pan,sizeof old);
            choir_render(&c,pair,1);et_render(&ref,&mono,1);
            int32_t sum=0;for(unsigned i=0;i<ECO_AGENTS;++i){sum+=choir_voice(&ref.core.a[i]);assert(abs(c.pan[i]-old[i])<=1);assert(abs(c.pan[i])<=128);}
            assert(ref.core.muted?(!pair[0]&&!pair[1]):sum==mono);
            assert((int)pair[0]+pair[1]==mono);
            if(n>=12256&&n<24000)assert(abs(pair[0]-pair[1])<=1);
        }
        assert(!memcmp(&c.tending.core,&ref.core,sizeof ref.core));
        assert(choir_reset(&c,seed,preset,q,256));for(unsigned i=0;i<ECO_AGENTS;++i)assert(c.pan[i]==0);
    }
    puts("PASS 12 seed/preset cases: voice reconstruction, width slew, mute/unmute, reset, mono fold");
}
int main(int argc,char **argv){
    if(argc==1){exercise();return 0;}
    if(argc!=4)return 2;
    unsigned width=(unsigned)strtoul(argv[2],NULL,10),chunk=(unsigned)strtoul(argv[3],NULL,10);
    if(width>256||!chunk||chunk>2400)return 2;
    FILE *f=fopen(argv[1],"wbx");if(!f)return 2;
    EcoChoir c;EcoTending ref;assert(choir_reset(&c,991,1,scene(0),width));assert(et_reset(&ref,991,1,scene(0)));
    assert(!choir_width(&c,257));assert(c.width==width);assert(!choir_reset(&c,991,3,scene(0),width));
    header(f,481*2400);unsigned moves=0;uint64_t sides=0;unsigned peak=0;
    for(unsigned b=0;b<=480;++b){
        EcoTendingRequest q=scene(b);
        if(b<480){assert(et_offer(&c.tending,q));assert(et_offer(&ref,q));}else{et_mute(&c.tending,1);et_mute(&ref,1);}
        int16_t pcm[4800],mono[2400];
        for(unsigned i=0;i<2400;){unsigned n=2400-i;if(n>chunk)n=chunk;choir_render(&c,pcm+2*i,n);et_render(&ref,mono+i,n);i+=n;}
        assert(!memcmp(&c.tending.core,&ref.core,sizeof ref.core));assert(c.tending.remaining==ref.remaining);
        for(unsigned i=0;i<2400;++i){int l=pcm[2*i],r=pcm[2*i+1];assert(l+r==mono[i]);if(!width)assert(abs(l-r)<=1);if(b==480)assert(!l&&!r);sides+=(uint64_t)abs(l-r);if((unsigned)abs(l)>peak)peak=(unsigned)abs(l);if((unsigned)abs(r)>peak)peak=(unsigned)abs(r);le(f,(uint16_t)l,2);le(f,(uint16_t)r,2);}
        moves=c.tending.core.moves;
    }
    assert(!fclose(f));
    assert(choir_reset(&c,991,1,scene(0),256));int16_t pair[2];choir_render(&c,pair,1);assert(choir_width(&c,0));for(unsigned i=0;i<128;++i){int16_t old[ECO_AGENTS];memcpy(old,c.pan,sizeof old);choir_render(&c,pair,1);for(unsigned j=0;j<ECO_AGENTS;++j)assert(abs(c.pan[j]-old[j])<=1);}for(unsigned j=0;j<ECO_AGENTS;++j)assert(c.pan[j]==0);
    printf("PASS width=%u moves=%u sum_abs_side=%llu peak=%u adapter=%zu bytes\n",width,moves,(unsigned long long)sides,peak,sizeof(EcoChoir)-sizeof(EcoTending));return 0;
}
