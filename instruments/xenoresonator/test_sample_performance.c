#include "sample_performance.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int16_t a_pcm[144137], b_pcm[144137];
static unsigned comparisons, contrasts;
static uint32_t trace = 2166136261u;

static void render(XenoSamplePerformance *p, Xeno *s, size_t frames, unsigned part) {
    const size_t sizes[] = {1, 119, 120, 121, 7013};
    for (size_t off = 0; off < frames;) {
        size_t n = sizes[part++ % 5];
        if (n > frames - off) n = frames - off;
        xeno_performance_render(p, s, a_pcm + off, n);
        off += n;
    }
}
static unsigned mix(unsigned a, unsigned b, unsigned pos) {
    return (a * (127 - pos) + b * pos + 63) / 127;
}
static void oracle(Xeno *s, XenoMaterialPatch target, unsigned steps, unsigned tail) {
    XenoMaterialPatch start = {s->material, s->excitation, s->damping, s->coupling};
    for (unsigned i = 0; i < steps; ++i) {
        xeno_render(s, b_pcm + i * XENO_MORPH_QUANTUM, XENO_MORPH_QUANTUM);
        unsigned pos = (127 * (i + 1) + steps / 2) / steps;
        xeno_controls(s, mix(start.excitation,target.excitation,pos),
            mix(start.damping,target.damping,pos), mix(start.coupling,target.coupling,pos));
        unsigned material = pos < 64 ? start.material : target.material;
        if (s->material != material) xeno_material(s, material);
    }
    xeno_render(s, b_pcm + steps * XENO_MORPH_QUANTUM, tail);
}
static void check(const Xeno *a, const Xeno *b, size_t n) {
    assert(!memcmp(a,b,sizeof *a));
    assert(!memcmp(a_pcm,b_pcm,n*sizeof *a_pcm));
    for(size_t i=0;i<n;++i) {
        assert(a_pcm[i]>-24000 && a_pcm[i]<24000);
        trace=(trace^(uint16_t)a_pcm[i])*16777619u;
    }
    ++comparisons;
}
static void trial(unsigned from, unsigned to, unsigned steps, unsigned seed) {
    XenoSamplePerformance p = {0}; Xeno a,b,fixed;
    assert(xeno_performance_reset(&p,&a,seed,from));
    assert(xeno_performance_controls(&p,&a,from,111,1,12));
    xeno_strike(&a,48+seed,115);
    b=fixed=a;
    assert(xeno_memory_store(&p.bank,1,to,45,0,127));
    XenoMaterialPatch target=p.bank.slot[1];
    assert(xeno_performance_recall(&p,&a,1,steps));
    assert(!memcmp(&a,&b,sizeof a)); /* no initial jump or retrigger */
    assert(xeno_memory_store(&p.bank,1,(to+1)%4,1,127,0));
    size_t n=steps*XENO_MORPH_QUANTUM+137;
    render(&p,&a,n,seed); oracle(&b,target,steps,137); check(&a,&b,n);
    assert(!p.morph.active && a.held && a.note==48+seed);
    xeno_render(&fixed,a_pcm,n);
    if(memcmp(a_pcm,b_pcm,n*sizeof *a_pcm)) ++contrasts;
}
static void lifecycle(unsigned material, unsigned seed) {
    XenoSamplePerformance p={0}; Xeno a,b;
    assert(xeno_performance_reset(&p,&a,seed,material));
    assert(xeno_memory_capture(&p.bank,0,&a));
    assert(xeno_memory_store(&p.bank,1,(material+1)%4,120,0,127));
    xeno_strike(&a,55,120);
    assert(xeno_performance_recall(&p,&a,1,800));
    render(&p,&a,23881,seed);
    b=a; XenoSamplePerformance saved=p;
    assert(!xeno_performance_recall(&p,&a,2,20));
    assert(!xeno_performance_recall(&p,&a,0,0));
    assert(!xeno_performance_recall(&p,&a,0,1201));
    assert(!xeno_performance_controls(&p,&a,4,0,0,0));
    assert(!xeno_performance_reset(&p,&a,seed,4));
    assert(xeno_performance_controls(&p,&a,a.material,a.excitation,a.damping,a.coupling));
    assert(!memcmp(&a,&b,sizeof a) && !memcmp(&p,&saved,sizeof p));
    assert(xeno_performance_recall(&p,&a,0,17));
    assert(!memcmp(&a,&b,sizeof a));
    xeno_release(&a); xeno_release(&b);
    render(&p,&a,2177,seed); oracle(&b,p.bank.slot[0],17,137); check(&a,&b,2177);
    assert(!a.held && !p.morph.active);
    assert(xeno_performance_recall(&p,&a,1,800));
    render(&p,&a,331,seed);
    assert(xeno_performance_controls(&p,&a,material,80,3,90));
    assert(!p.morph.active); b=a;
    xeno_strike(&a,52,100); xeno_strike(&b,52,100);
    render(&p,&a,7013,seed); xeno_render(&b,b_pcm,7013); check(&a,&b,7013);
    assert(xeno_performance_recall(&p,&a,1,800));
    xeno_performance_panic(&p,&a);
    render(&p,&a,7013,seed); for(unsigned i=0;i<7013;++i) assert(!a_pcm[i]);
    assert(!p.morph.active && !a.held);
    XenoMaterialMemory bank=p.bank;
    assert(xeno_performance_reset(&p,&a,seed,material));
    assert(!memcmp(&bank,&p.bank,sizeof bank));
    xeno_strike(&a,52,100); render(&p,&a,7013,seed);
    unsigned nonzero=0; for(unsigned i=0;i<7013;++i) nonzero+=a_pcm[i]!=0;
    assert(nonzero>100);
}
int main(void) {
    unsigned durations[]={1,17,800,1200};
    for(unsigned a=0;a<4;++a) for(unsigned b=0;b<4;++b)
        for(unsigned d=0;d<4;++d) for(unsigned seed=1;seed<=2;++seed)
            trial(a,b,durations[d],seed);
    for(unsigned a=0;a<4;++a) for(unsigned seed=1;seed<=2;++seed) lifecycle(a,seed);
    assert(contrasts>100);
    printf("%u exact PCM/state comparisons; %u contrasts; adapter %zu B; trace %08lx\n",
        comparisons,contrasts,sizeof(XenoSamplePerformance),(unsigned long)trace);
    return 0;
}
