/* SYNTH #3: host-only stereo audition; no target ABI or wire mapping.
 * Uses the unchanged bridge, including its smoothed voice replacement.
 * Build: cc -std=c11 -O2 xeno.c spatial_choir.c -o spatial-choir
 * Run: spatial-choir OUTPUT.wav center|spread|orbit (new file only).
 * The score below is editable C; pan belongs to material slots, not keys. */
#include "resonant_bridge.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
#ifdef NDEBUG
#error This audition renderer requires its execution assertions.
#endif

typedef struct { XenoBridge core; uint16_t pan[4], target[4]; } Spatial;
static int spatial_pan(Spatial *s,unsigned slot,unsigned value){
    if(slot>=4||slot>=s->core.keys.ensemble.count||value>256)return 0;
    s->target[slot]=(uint16_t)value;return 1;
}
static void spatial_reset(Spatial *s,unsigned count){
    assert(xb_reset(&s->core,42,2,count));
    for(unsigned i=0;i<4;i++)s->pan[i]=s->target[i]=128;
}
/* One bounded pan step per sample. Center is half amplitude in each channel;
 * no normalization, limiter or extra oscillator. The right channel takes
 * the rounding residual so L+R reproduces the existing mono exactly. */
static int16_t spatial_frame(Spatial *s,int16_t *stereo){
    int16_t mono;assert(xb_render(&s->core,&mono,1));
    int32_t left=0;unsigned count=s->core.keys.ensemble.count;
    for(unsigned i=0;i<count;i++){
        if(s->pan[i]<s->target[i])s->pan[i]++;
        else if(s->pan[i]>s->target[i])s->pan[i]--;
        left+=(int32_t)s->core.last[i]*(256-(int32_t)s->pan[i]);
    }
    left/=(int32_t)(256*count);int32_t right=(int32_t)mono-left;
    assert(left>=-32768&&left<=32767&&right>=-32768&&right<=32767);
    stereo[0]=(int16_t)left;stereo[1]=(int16_t)right;return mono;
}
static void prepare(XenoBridge *s){
    static const int m[4]={2,0,1,3},interval[4]={7,-5,12,0};
    static const int a[4]={105,75,92,65},b[4]={75,60,100,40};
    for(int i=0;i<4;i++){
        assert(xb_prepare(s,i,3,m[i],0,0));assert(xb_prepare(s,i,4,interval[i],0,0));
        assert(xb_prepare(s,i,7,0,a[i],0));assert(xb_prepare(s,i,7,1,b[i],0));
        assert(xb_prepare(s,i,0,96,0,72));
    }
    assert(xb_set(s,1,64));
}
/* Four slow chords, followed by an overlapping arpeggio and final release.
 * All pan versions use exactly this same score and bridge gestures. */
static void score(XenoBridge *s,unsigned t){
    static const unsigned chords[4][4]={{43,50,58,65},{46,53,60,69},{48,55,63,74},{41,53,60,67}};
    if(t<16000){unsigned phrase=t/4000,u=t%4000;
        if(u==200)assert(xb_pedal(s,1));
        for(unsigned j=0;j<4;j++){
            if(u==200+140*j)assert(xb_on(s,chords[phrase][j],105-5*j));
            if(u==320+140*j)assert(xb_off(s,chords[phrase][j]));
        }
        if(u==1800)assert(xb_set(s,1,110));
        if(u==2800)assert(xb_set(s,1,32));
        if(u==3400){assert(xb_pedal(s,0));assert(xb_set(s,1,64));}
    }else if(t<18000){unsigned u=t-16000;
        if(!u)assert(xb_pedal(s,1));
        if(u%125==0)assert(xb_on(s,48+(u/125*7)%29,100));
        if(u%125==100)assert(xb_off(s,48+(u/125*7)%29));
    }
    if(t==18000)assert(xb_pedal(s,0));
    if(t==18400)assert(xb_panic(s));
}
static unsigned triangle(unsigned x){x%=512;return x<=256?x:512-x;}
static void position(Spatial *s,int mode,unsigned t){
    static const unsigned spread[4]={16,240,80,176};
    if(mode==1&&t==0)for(unsigned i=0;i<4;i++)assert(spatial_pan(s,i,spread[i]));
    if(mode==2&&t%20==0)for(unsigned i=0;i<4;i++)assert(spatial_pan(s,i,triangle(t/8+128*i)));
}
static void put16(FILE *f,unsigned v){assert(fputc(v&255,f)!=EOF);assert(fputc((v>>8)&255,f)!=EOF);}
static void put32(FILE *f,uint32_t v){put16(f,v&65535);put16(f,v>>16);}
static void tag(FILE *f,const char *s){assert(fwrite(s,1,4,f)==4);}
int main(int argc,char **argv){
    if(argc!=3){fprintf(stderr,"usage: spatial-choir OUTPUT.wav center|spread|orbit\n");return 2;}
    int mode=!strcmp(argv[2],"center")?0:!strcmp(argv[2],"spread")?1:!strcmp(argv[2],"orbit")?2:-1;
    if(mode<0)return 2;
    Spatial s;XenoBridge reference;spatial_reset(&s,4);assert(xb_reset(&reference,42,2,4));
    assert(!spatial_pan(&s,4,128)&&!spatial_pan(&s,0,257)&&s.target[0]==128);
    prepare(&s.core);prepare(&reference);
    FILE *f=fopen(argv[1],"wbx");if(!f){perror(argv[1]);return 1;}
    const unsigned duration=18700,frames=duration*24;
    tag(f,"RIFF");put32(f,36+frames*4);tag(f,"WAVE");tag(f,"fmt ");put32(f,16);
    put16(f,1);put16(f,2);put32(f,XENO_RATE);put32(f,XENO_RATE*4);put16(f,4);put16(f,16);
    tag(f,"data");put32(f,frames*4);
    unsigned peak=0;uint64_t side=0;
    for(unsigned t=0;t<duration;t++){
        score(&s.core,t);score(&reference,t);position(&s,mode,t);
        int16_t ref[24];assert(xb_render(&reference,ref,24));
        for(unsigned j=0;j<24;j++){
            int16_t lr[2];int16_t mono=spatial_frame(&s,lr);
            assert(mono==ref[j]&&(int32_t)lr[0]+lr[1]==mono);
            if(t>=18400)assert(!lr[0]&&!lr[1]);
            for(unsigned k=0;k<2;k++){unsigned p=(unsigned)abs(lr[k]);if(p>peak)peak=p;put16(f,(uint16_t)lr[k]);}
            int32_t d=(int32_t)lr[0]-lr[1];side+=(uint64_t)((int64_t)d*d);
        }
    }
    assert(!fclose(f));printf("%s frames=%u peak=%u side_energy=%llu state=%zu mono-fold=exact panic=exact\n",argv[2],frames,peak,(unsigned long long)side,sizeof s);return 0;
}
