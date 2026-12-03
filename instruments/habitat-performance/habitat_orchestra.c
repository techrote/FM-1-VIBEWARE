/* Additive host performance seam. Frozen Habitat Live engine and feedback
 * remain authoritative. Contact and spatial macros apply at 100ms boundaries;
 * monitor balance is downstream of feedback and slews at one unit/sample. */
#include "habitat_live.c"
static unsigned bow,width,balance,monitor;
static int16_t orchestra_pcm[1280];
int ho_init(uint32_t seed,unsigned preset){
    if(!hl_init(seed,preset))return 0;
    bow=width=256;balance=monitor=256;return 1;
}
/* 0..10 retain hl_command semantics. 11 contact 0..256, 12 width 0..256,
 * 13 monitor ecology weight 0..768 (256 is original 1/3). */
int ho_command(int op,int a,int b,int c){
    if(!ready||stopped)return 0;
    if(op<=10)return hl_command(op,a,b,c);
    if(b||c||!range(a,0,op==13?768:256))return 0;
    switch(op){case 11:bow=(unsigned)a;return 1;
    case 12:width=(unsigned)a;return 1;
    case 13:balance=(unsigned)a;return 1;default:return 0;}
}
int ho_begin(void){
    unsigned already=started;
    if(!hl_begin())return 0;
    if(already||stopped)return 1;
    for(int i=0;i<4;i++){
        int a=panel_state(i,4),b=panel_state(i,5),p=panel_pan(i,0);
        if(!panel_command(6,i,a*(int)bow/256,b*(int)bow/256,0))return 0;
        if(!panel_command(10,i,128+(p-128)*(int)width/256,0,0))return 0;
    }
    return 1;
}
static int16_t ho_mix(int16_t x,int16_t e,unsigned w){
    int32_t v=(int32_t)x*(int32_t)(768u-w)+(int32_t)e*(int32_t)w;
    return (int16_t)(v/768-(v<0&&v%768!=0));
}
/* Five interleaved channels: original stems L,R,E then monitor L,R. */
int16_t *ho_render(unsigned n){
    if(!ready||!n||n>256)return 0;
    for(unsigned j=0;j<n;){
        if(!offset&&!ho_begin())return 0;
        unsigned k=limit(n-j,HL_BLOCK-offset);
        int16_t *p=hl_render(k);if(!p)return 0;
        for(unsigned i=0;i<k;i++){
            if(monitor<balance)++monitor;else if(monitor>balance)--monitor;
            unsigned z=5*(j+i);int16_t l=p[3*i],r=p[3*i+1],e=p[3*i+2];
            orchestra_pcm[z]=l;orchestra_pcm[z+1]=r;orchestra_pcm[z+2]=e;
            orchestra_pcm[z+3]=ho_mix(l,e,monitor);orchestra_pcm[z+4]=ho_mix(r,e,monitor);
        }j+=k;
    }return orchestra_pcm;
}
/* Actual local state only. 17..20 macro requests/current monitor weight;
 * 21..24 contact A, 25..28 contact B, 29..32 applied pan. */
int ho_state(int field){
    if(!ready)return -1;
    if(field<=16)return hl_state(field);
    switch(field){case 17:return (int)bow;case 18:return (int)width;
    case 19:return (int)balance;case 20:return (int)monitor;default:break;}
    if(range(field,21,24))return panel_state(field-21,4);
    if(range(field,25,28))return panel_state(field-25,5);
    if(range(field,29,32))return panel_pan(field-29,1);
    return -1;
}
