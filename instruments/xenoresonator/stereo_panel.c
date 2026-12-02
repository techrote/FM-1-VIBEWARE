/* Host-only stereo successor: unchanged mono panel and bridge, no wire ABI. */
#define panel_init mono_init
#define panel_command mono_command
#include "poly_panel.c"
#undef panel_init
#undef panel_command
static uint16_t pan[4],target[4];
static int16_t stereo[512];
int panel_init(uint32_t seed,int count){
    if(!mono_init(seed,count))return 0;
    for(unsigned i=0;i<4;i++)pan[i]=target[i]=128;
    return 1;
}
/* Op 10: broadcast width 0..256, or individual slot position 0..256.
 * Width is symmetric and atomic. Zero means centered; no gain boost. */
int panel_command(int op,int slot,int a,int b,int c){
    if(op!=10)return mono_command(op,slot,a,b,c);
    if(!xk_valid(&voice.keys)||!range(slot,-1,(int)voice.keys.ensemble.count-1)||!range(a,0,256)||b||c)return 0;
    if(slot>=0)target[slot]=(uint16_t)a;
    else{
        static const int offset[4]={-128,128,-64,64};
        for(unsigned i=0;i<voice.keys.ensemble.count;i++)target[i]=(uint16_t)(128+offset[i]*a/256);
    }
    return 1;
}
int panel_pan(int slot,int applied){
    if(!xk_valid(&voice.keys)||!range(slot,0,(int)voice.keys.ensemble.count-1)||!range(applied,0,1))return -1;
    return applied?pan[slot]:target[slot];
}
int16_t *panel_stereo(unsigned n){
    if(n>256||!xk_valid(&voice.keys))return 0;
    unsigned count=voice.keys.ensemble.count;
    for(unsigned j=0;j<n;j++){
        int16_t mono;
        if(!xb_render(&voice,&mono,1))return 0;
        int32_t left=0;
        for(unsigned i=0;i<count;i++){
            if(pan[i]<target[i])pan[i]++;
            else if(pan[i]>target[i])pan[i]--;
            left+=(int32_t)voice.last[i]*(256-(int32_t)pan[i]);
        }
        left/=(int32_t)(256*count);
        int32_t right=(int32_t)mono-left;
        if(!range(left,-32768,32767)||!range(right,-32768,32767))return 0;
        stereo[2*j]=(int16_t)left;stereo[2*j+1]=(int16_t)right;
    }
    return stereo;
}
