/* Actual pinned-core score and focused optional control regression. */
#include "sympathetic_interval.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define STEP 120u
#define BLOCKS 2420u
static int16_t samples[BLOCKS*STEP], replay[BLOCKS*STEP];
static void put16(FILE *f, unsigned v) { fputc((int)(v&255u),f); fputc((int)((v>>8)&255u),f); }
static void put32(FILE *f, unsigned v) { put16(f,v); put16(f,v>>16); }
static void wav(const char *path, const int16_t *p) {
    FILE *f=fopen(path,"wbx"); if(!f){perror(path);exit(1);}
    unsigned bytes=2u*BLOCKS*STEP;
    fwrite("RIFF",1,4,f);put32(f,36+bytes);fwrite("WAVEfmt ",1,8,f);put32(f,16);
    put16(f,1);put16(f,1);put32(f,XENO_RATE);put32(f,2*XENO_RATE);put16(f,2);put16(f,16);
    fwrite("data",1,4,f);put32(f,bytes);
    for(unsigned i=0;i<BLOCKS*STEP;i++)put16(f,(uint16_t)p[i]);
    if(ferror(f)||fclose(f)){fprintf(stderr,"WAV write failed\n");exit(1);}
}
static void control_test(void) {
    Xeno a,b,c; int16_t p[127];
    for(unsigned m=0;m<4;m++)for(unsigned n=36;n<=84;n++){
        xeno_reset(&a,42,m);xeno_controls(&a,85,0,100);xeno_strike(&a,n,100);xeno_render(&a,p,127);
        for(int k=-12;k<=12;k++){
            b=a; assert(xeno_sympathetic_interval(&b,k));
            int note=(int)n+k; if(note<36)note=36;if(note>84)note=84;
            c=a;c.note=(uint8_t)note;xeno_material(&c,m);
            for(unsigned i=3;i<6;i++){assert(b.cs[i]==c.cs[i]&&b.sn[i]==c.sn[i]);b.cs[i]=a.cs[i];b.sn[i]=a.sn[i];}
            assert(!memcmp(&a,&b,sizeof a));
        }
        b=a;assert(!xeno_sympathetic_interval(&b,-13)&&!xeno_sympathetic_interval(&b,13));assert(!memcmp(&a,&b,sizeof a));
        assert(xeno_sympathetic_interval(&b,0));assert(!memcmp(&a,&b,sizeof a));
        assert(xeno_sympathetic_interval(&b,7));xeno_strike(&a,n,90);xeno_strike(&b,n,90);assert(!memcmp(&a,&b,sizeof a));
    }
}
static Xeno score(unsigned seed,unsigned m,unsigned arm,unsigned coupling,unsigned partition,int16_t *p) {
    static const unsigned notes[]={48,55,51,60,53,58,46,57,50,62,55,48};
    static const int intervals[]={7,-5,12,3,-7,5,0,-12,7,4,-5,0};
    Xeno s; xeno_reset(&s,seed,m);xeno_controls(&s,76,0,coupling);
    for(unsigned b=0;b<BLOCKS;b++){
        unsigned j=b/190u, t=b%190u;
        if(j<12){
            if(t==0){xeno_strike(&s,notes[j],90u+(j%4u)*10u);if(arm==1)assert(xeno_sympathetic_interval(&s,7));}
            if(t==1&&arm==2)assert(xeno_sympathetic_interval(&s,intervals[j]));
            if(t==6&&arm==2)assert(xeno_sympathetic_interval(&s,-intervals[j]));
            if(t==12&&arm==2)assert(xeno_sympathetic_interval(&s,0));
            if(t==140)xeno_release(&s);
        }
        if(b==2280)xeno_panic(&s);
        unsigned remain=STEP,off=b*STEP;
        while(remain){unsigned n=remain<partition?remain:partition;xeno_render(&s,p+off,n);off+=n;remain-=n;}
    }
    for(unsigned i=2280u*STEP;i<BLOCKS*STEP;i++)assert(p[i]==0);
    return s;
}
int main(int argc,char **argv){
    if(argc>2)return 2;
    control_test();
    puts("seed,material,arm,peak,changed_frames,early_changed_frames");
    for(unsigned seed=7;seed<=42;seed+=35)for(unsigned m=0;m<4;m++){
        /* Uncoupled body B cannot affect the actual PCM. */
        score(seed,m,0,0,STEP,samples);score(seed,m,2,0,37,replay);assert(!memcmp(samples,replay,sizeof samples));
        score(seed,m,0,100,STEP,samples);
        for(unsigned arm=0;arm<3;arm++){
            Xeno a=score(seed,m,arm,100,STEP,replay);int16_t *check=malloc(sizeof replay);assert(check);
            Xeno b=score(seed,m,arm,100,37,check);assert(!memcmp(check,replay,sizeof replay)&&!memcmp(&a,&b,sizeof a));free(check);
            unsigned peak=0,changed=0,early=0;
            for(unsigned i=0;i<BLOCKS*STEP;i++){unsigned v=(unsigned)abs(replay[i]);if(v>peak)peak=v;if(replay[i]!=samples[i]){changed++;if(i<STEP)early++;}}
            assert(peak>0&&peak<32767);assert(arm?changed>0:changed==0);if(arm==2)assert(!early);
            printf("%u,%u,%u,%u,%u,%u\n",seed,m,arm,peak,changed,early);
            if(argc==2&&seed==42){char path[512];int n=snprintf(path,sizeof path,"%s/m%u-a%u.wav",argv[1],m,arm);if(n<0||(size_t)n>=sizeof path)return 2;wav(path,replay);}
        }
    }
    return 0;
}
