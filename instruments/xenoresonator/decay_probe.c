#include "xeno.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#define N (XENO_RATE*2u)
static int16_t a[N],b[N];
static const unsigned patches[6][4]={{0,54,0,100},{0,115,92,12},{1,48,24,65},{2,105,0,100},{2,127,42,14},{3,118,9,80}};
static void setup(Xeno *s,unsigned p){xeno_reset(s,42,patches[p][0]);xeno_controls(s,patches[p][1],patches[p][2],patches[p][3]);}
static unsigned mag(int16_t x){return (unsigned)(x<0?-(int)x:x);}
static void render(Xeno*s,int16_t*out,unsigned step){for(unsigned i=0;i<N;){unsigned n=N-i<step?N-i:step;xeno_render(s,out+i,n);i+=n;}}
int main(void){
    const unsigned notes[]={36,60,84},vel[]={32,80,127};
    puts("patch,note,velocity,peak,last_nonzero,last_60db,energy,hash,body_b_10ms");
    for(unsigned p=0;p<6;p++)for(unsigned n=0;n<3;n++)for(unsigned v=0;v<3;v++){
        Xeno s,t;setup(&s,p);t=s;xeno_strike(&s,notes[n],vel[v]);xeno_strike(&t,notes[n],vel[v]);
        xeno_render(&s,a,240);unsigned bb=0;for(unsigned m=3;m<6;m++)bb+=xeno_mode_level(&s,m);
        for(unsigned i=240;i<N;){unsigned step=N-i<128?N-i:128;xeno_render(&s,a+i,step);i+=step;}
        render(&t,b,257);assert(!memcmp(a,b,sizeof a));assert(!memcmp(&s,&t,sizeof s));
        unsigned peak=0,last=0,above=0;unsigned long long energy=0;uint32_t hash=2166136261u;
        for(unsigned i=0;i<N;i++){unsigned m=mag(a[i]);if(m>peak)peak=m;if(m)last=i+1;if(m>=33)above=i+1;energy+=(unsigned long long)m*m;hash=(hash^(uint16_t)a[i])*16777619u;}
        assert(peak>33&&peak<24000);xeno_release(&s);render(&s,b,128);for(unsigned i=N-XENO_RATE/2;i<N;i++)assert(!b[i]);
        xeno_panic(&s);render(&s,b,128);for(unsigned i=0;i<N;i++)assert(!b[i]);
        printf("%u,%u,%u,%u,%u,%u,%llu,%08x,%u\n",p,notes[n],vel[v],peak,last,above,energy,(unsigned)hash,bb);
    }
    /* Stress rapidly changing material, controls and retrigger; deterministic partitions. */
    Xeno s,t;xeno_reset(&s,7,0);t=s;uint32_t rng=123;unsigned peak=0;
    for(unsigned i=0;i<20000;i++){
        rng=rng*1664525u+1013904223u;
        unsigned m=(rng>>8)%4,d=(i%2)?(rng>>16)%24:(rng>>16)%128,e=rng%128,c=(rng>>24)%128;
        xeno_material(&s,m);xeno_material(&t,m);xeno_controls(&s,e,d,c);xeno_controls(&t,e,d,c);
        xeno_strike(&s,36+(rng%49),rng%128);xeno_strike(&t,36+(rng%49),rng%128);
        if(i%7==0){xeno_release(&s);xeno_release(&t);}if(i%31==0){xeno_panic(&s);xeno_panic(&t);}
        xeno_render(&s,a,64);xeno_render(&t,b,13);xeno_render(&t,b+13,51);assert(!memcmp(a,b,128));assert(!memcmp(&s,&t,sizeof s));
        for(unsigned j=0;j<64;j++){unsigned x=mag(a[j]);if(x>peak)peak=x;assert(x<24000);}for(unsigned j=0;j<6;j++)assert(xeno_mode_level(&s,j)<=131070u);
    }
    fprintf(stderr,"stress PASS 1280000 frames; peak=%u state=%zu\n",peak,sizeof(Xeno));
    return 0;
}
