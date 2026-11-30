/* Ecophon native seed gallery: actual local core, not device telemetry.
 * cc -std=c11 -O2 -Wall -Wextra -Werror ecophon.c seed_gallery.c -o seed_gallery
 * seed_gallery [seed preset [output-prefix]]; no arguments scans 27 pairs.
 */
#include "habitat_arc.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { unsigned peak, quiet, longest, empty, end, recovery; uint64_t energy; } Stats;
static void fail(const char *why) { fprintf(stderr,"%s\n",why); exit(1); }
static void put(FILE *f,uint32_t v,unsigned n) {
    while(n--) { if(fputc((int)(v&255u),f)==EOF) fail("write failed"); v>>=8; }
}
static FILE *wav(const char *prefix,const char *arm) {
    if(!prefix) return NULL;
    char path[4096]; int n=snprintf(path,sizeof path,"%s-%s.wav",prefix,arm);
    if(n<0||(size_t)n>=sizeof path) fail("output path too long");
    FILE *f=fopen(path,"wb"); if(!f) fail("cannot open WAV");
    const uint32_t bytes=2u*ECO_ARC_FRAMES*ECO_ARC_BLOCKS;
    if(fwrite("RIFF",1,4,f)!=4) fail("write failed");
    put(f,36u+bytes,4); if(fwrite("WAVEfmt ",1,8,f)!=8) fail("write failed");
    put(f,16,4); put(f,1,2); put(f,1,2); put(f,ECO_RATE,4); put(f,ECO_RATE*2u,4);
    put(f,2,2); put(f,16,2); if(fwrite("data",1,4,f)!=4) fail("write failed"); put(f,bytes,4);
    return f;
}
static void measure(Stats *s,const Eco *e,const int16_t *pcm,unsigned block,FILE *f) {
    uint64_t energy=0; unsigned living=0;
    for(unsigned i=0;i<ECO_AGENTS;++i) {
        living+=e->a[i].alive; assert(e->a[i].energy<=ECO_CAP&&e->a[i].envelope<=3000);
    }
    for(unsigned i=0;i<ECO_PATCHES;++i) assert(e->resource[i]<=ECO_CAP);
    assert(living==5u+e->births-e->deaths&&living<=ECO_AGENTS);
    assert(e->ticks==(block+1u)*10u);
    for(unsigned i=0;i<ECO_ARC_FRAMES;++i) {
        int32_t v=pcm[i]; unsigned a=(unsigned)(v<0?-v:v);
        assert(a<=24000); if(a>s->peak) s->peak=a; energy+=(uint64_t)(v*v);
        if(f) put(f,(uint16_t)v,2);
    }
    /* Quiet = whole 100 ms block RMS <=32 PCM units (~-60 dBFS). */
    s->quiet=energy<=UINT64_C(1024)*ECO_ARC_FRAMES?s->quiet+1u:0u;
    if(s->quiet>s->longest) s->longest=s->quiet;
    s->empty+=living==0; s->end=living; s->energy+=energy;
    if(block>=120u&&living>=3u&&!s->recovery) s->recovery=block+1u;
}
static void pair(uint32_t seed,unsigned preset,const char *prefix) {
    Eco e[2]; EcoArc a[2]={{0}}; Stats s[2]={{0}};
    int16_t pcm[2][ECO_ARC_FRAMES]; unsigned different=0;
    FILE *f[2]={wav(prefix,"arc"),wav(prefix,"steady")};
    for(unsigned i=0;i<2;++i) { eco_reset(&e[i],seed,preset); if(!eco_arc_arm(&a[i],&e[i])) fail("arc arm failed"); }
    for(unsigned b=0;b<ECO_ARC_BLOCKS;++b) {
        if(b==40u) eco_arc_cancel(&a[1]); /* matched first four seconds; then hold Mutualism */
        for(unsigned i=0;i<2;++i) {
            eco_arc_render(&a[i],&e[i],pcm[i],ECO_ARC_FRAMES); measure(&s[i],&e[i],pcm[i],b,f[i]);
        }
        if(b<40u) assert(!memcmp(pcm[0],pcm[1],sizeof pcm[0])&&!memcmp(&e[0],&e[1],sizeof(Eco)));
        else for(unsigned i=0;i<ECO_ARC_FRAMES;++i) different+=pcm[0][i]!=pcm[1][i];
    }
    assert(!a[0].active&&a[0].completed==240&&e[0].fertility==255&&e[0].sharing==220&&e[0].pressure==0);
    assert(e[1].fertility==180&&e[1].sharing==200&&e[1].pressure==40&&different);
    for(unsigned i=0;i<2;++i) {
        assert(s[i].energy&&s[i].peak); eco_mute(&e[i],1); eco_arc_render(&a[i],&e[i],pcm[i],ECO_ARC_FRAMES);
        for(unsigned k=0;k<ECO_ARC_FRAMES;++k) assert(!pcm[i][k]);
        if(f[i]&&fclose(f[i])) fail("close failed");
    }
    printf("%lu,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",(unsigned long)seed,preset,different,
        s[0].peak,s[1].peak,s[0].longest,s[1].longest,s[0].empty,s[0].end,s[1].end,s[0].recovery);
}
static uint32_t number(const char *s,uint32_t max) {
    char *end; errno=0; if(!*s||strspn(s,"0123456789")!=strlen(s)) fail("invalid decimal argument");
    unsigned long v=strtoul(s,&end,10); if(errno||*end||v>max) fail("argument out of range"); return (uint32_t)v;
}
int main(int argc,char **argv) {
    static const uint32_t seeds[]={1,2,3,17,42,99,255,65535,UINT32_MAX};
    if(argc!=1&&argc!=3&&argc!=4) fail("usage: seed_gallery [seed preset [output-prefix]]");
    puts("seed,preset,different_frames,arc_peak,steady_peak,arc_longest_quiet_blocks,steady_longest_quiet_blocks,arc_empty_blocks,arc_final_living,steady_final_living,arc_first_3plus_after_drought_block_end");
    if(argc>1) pair(number(argv[1],UINT32_MAX),number(argv[2],2),argc==4?argv[3]:NULL);
    else for(unsigned p=0;p<3;++p) for(unsigned i=0;i<sizeof seeds/sizeof *seeds;++i) pair(seeds[i],p,NULL);
    return 0;
}
