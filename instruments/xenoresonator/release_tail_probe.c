/* Host-only actual-core release-tail audition. Raw signed PCM16 stdout. */
#include "resonant_bridge.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#define N 24000u
static int16_t pcm[16*N];
static void emit(size_t n){
    for(size_t i=0;i<n;i++){
        uint16_t v=(uint16_t)pcm[i];
        if(fputc(v&255,stdout)==EOF||fputc(v>>8,stdout)==EOF)exit(2);
    }
}
static void render(Xeno *s,size_t start,size_t n,unsigned chunk){
    while(n){size_t k=n<chunk?n:chunk;xeno_render(s,pcm+start,k);start+=k;n-=k;}
}
static void bridge(XenoBridge *s,size_t start,size_t n,unsigned chunk){
    while(n){size_t k=n<chunk?n:chunk;assert(xb_render(s,pcm+start,k));start+=k;n-=k;}
}
static void single(unsigned chunk){
    for(unsigned m=0;m<4;m++)for(unsigned d=0;d<=24;d+=12)for(unsigned note=48;note<=72;note+=12){
        Xeno s;xeno_reset(&s,123,m);xeno_controls(&s,60,d,24);xeno_strike(&s,note,100);
        render(&s,0,480,chunk);xeno_release(&s);assert(!s.held&&!s.burst);
        render(&s,480,N-480,chunk);xeno_panic(&s);render(&s,N,240,chunk);
        for(size_t j=N;j<N+240;j++)assert(pcm[j]==0);
        emit(N+240);
    }
}
static void music(unsigned chunk){
    XenoBridge s;assert(xb_reset(&s,2718,0,4));assert(xb_set(&s,1,72));
    static const unsigned chords[6][4]={{48,55,60,64},{50,57,62,65},{45,52,60,64},{46,53,58,62},{43,50,58,65},{48,55,62,67}};
    size_t at=0;
    for(unsigned k=0;k<6;k++){
        assert(xb_prepare(&s,-1,3,k%2?2:0,0,0));
        assert(xb_prepare(&s,-1,0,64,0,36));
        assert(xb_prepare(&s,-1,7,0,88,0));assert(xb_prepare(&s,-1,7,1,48,0));
        for(unsigned j=0;j<4;j++){
            assert(xb_on(&s,chords[k][j],(unsigned)(100-9*j)));
            bridge(&s,at,1200,chunk);at+=1200;
        }
        assert(xb_pedal(&s,1));
        for(unsigned j=0;j<4;j++)assert(xb_off(&s,chords[k][j]));
        bridge(&s,at,4800,chunk);at+=4800;
        assert(xb_pedal(&s,0));
        bridge(&s,at,38400,chunk);at+=38400;
    }
    assert(xb_on(&s,60,127));bridge(&s,at,480,chunk);at+=480;
    assert(xb_panic(&s));bridge(&s,at,N,chunk);
    for(size_t j=at;j<at+N;j++)assert(pcm[j]==0);
    emit(at+N);
}
int main(int argc,char **argv){
    if(argc!=3)return 1;
    unsigned chunk=(unsigned)strtoul(argv[2],NULL,10);if(!chunk||chunk>4096)return 1;
    if(!strcmp(argv[1],"single"))single(chunk);else if(!strcmp(argv[1],"music"))music(chunk);else return 1;
    return fflush(stdout)==EOF?2:0;
}
