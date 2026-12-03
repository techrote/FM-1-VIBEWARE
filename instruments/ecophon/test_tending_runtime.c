#include "tending_runtime.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static EcoTendingRequest scene(unsigned n,unsigned strength){
    const EcoTendingRequest q[]={{95,65,130,5,0,0},{30,25,210,3,0,0},{145,150,85,7,0,0},{180,90,115,4,0,1}};
    EcoTendingRequest r=q[n];r.strength=strength;return r;
}
static void put(FILE *f,unsigned x,unsigned n){while(n--){assert(fputc((int)(x&255u),f)!=EOF);x>>=8;}}
static void tag(FILE *f,const char *s){assert(fwrite(s,1,4,f)==4);}
static void header(FILE *f,unsigned frames){tag(f,"RIFF");put(f,36+frames*2,4);tag(f,"WAVE");tag(f,"fmt ");put(f,16,4);put(f,1,2);put(f,1,2);put(f,ECO_RATE,4);put(f,ECO_RATE*2,4);put(f,2,2);put(f,16,2);tag(f,"data");put(f,frames*2,4);}
static void tests(void){
    EcoTending t;EcoTendingRequest q=scene(0,100),r=scene(1,100);int16_t a[2400];
    assert(et_reset(&t,991,1,q));et_render(&t,a,1);assert(et_snapshot(&t).remaining==2399);
    assert(et_offer(&t,r));r.target=8;assert(et_offer(&t,r));r.target=9;assert(!et_offer(&t,r));
    et_render(&t,a,2399);assert(et_snapshot(&t).target==5);et_render(&t,a,1);assert(et_snapshot(&t).target==8);
    et_mute(&t,1);et_render(&t,a,2400);for(unsigned i=0;i<2400;++i)assert(!a[i]);
    assert(et_reset(&t,991,1,q));assert(et_snapshot(&t).target==5&&!et_snapshot(&t).muted&&!et_snapshot(&t).ticks);
    EcoTendingRequest bad=q;bad.strength=101;assert(!et_reset(&t,1,1,bad));assert(et_snapshot(&t).target==5);
    assert(!et_reset(&t,1,3,q));
    EcoTending u;int16_t x[5001],y[5001];
    assert(et_reset(&t,991,1,q)&&et_reset(&u,991,1,q));
    et_render(&t,x,5001);for(unsigned off=0;off<5001;){unsigned n=5001-off;if(n>127)n=127;et_render(&u,y+off,n);off+=n;}
    assert(!memcmp(x,y,sizeof x));assert(et_snapshot(&t).remaining==et_snapshot(&u).remaining);
    printf("PASS: immediate mute, latest valid request, boundary, reset, invalid rejection, cross-boundary partition; adapter %zu bytes (core %zu)\n",sizeof t,sizeof t.core);
}
int main(int argc,char **argv){
    if(argc==1){tests();return 0;}
    if(argc!=5)return 2;
    unsigned strength=(unsigned)strtoul(argv[2],NULL,10),chunk=(unsigned)strtoul(argv[3],NULL,10),live=(unsigned)strtoul(argv[4],NULL,10);
    if(strength>100||!chunk||chunk>2400||live>1)return 2;
    FILE *f=fopen(argv[1],"wbx");if(!f)return 2;
    EcoTending t;assert(et_reset(&t,991,1,scene(0,strength)));header(f,481*2400);
    for(unsigned b=0;b<=480;++b){
        unsigned si=b/120;if(si>3)si=3;EcoTendingRequest q=scene(si,strength);
        if(live&&b>=180&&b<300){q.target=8;q.fertility=230;q.pressure=40;q.sharing=180;}
        if(live&&b>=300&&b<360){q.target=2;q.contraction=1;q.fertility=30;q.pressure=220;}
        if(b<480)assert(et_offer(&t,q));else et_mute(&t,1);
        int16_t pcm[2400];for(unsigned i=0;i<2400;){unsigned n=2400-i;if(n>chunk)n=chunk;et_render(&t,pcm+i,n);i+=n;}
        EcoTendingSnapshot v=et_snapshot(&t);assert(v.population<=8&&v.resources<=16384);
        for(unsigned i=0;i<2400;++i){if(b==480)assert(!pcm[i]);put(f,(uint16_t)pcm[i],2);}
        printf("%u,%u,%u,%u,%u,%u,%u\n",b,v.target,v.population,v.resources,v.fertility,v.sharing,v.pressure);
    }
    assert(!fclose(f));return 0;
}
