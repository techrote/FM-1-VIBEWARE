/* QA #7: independent POSIX guard-page length-delimited endpoint witness.
 * Actual portable synthesis and semantic admission; not a wire/ISR test.
 * Build from root with GCC/Clang: -std=c11 -O2 -Wall -Wextra -Werror
 * -fsanitize=undefined -fno-sanitize-recover=all instruments/voxform/voxform.c
 * instruments/tts_population/population.c qualification/qa037_population_byte_ingress.c
 */
#define _DEFAULT_SOURCE
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include "../platform/companion/population_endpoint.h"

typedef struct { vf_plan p; CvControls c; unsigned count, refuse; } Sink;
static int copy(void *arg,const vf_plan *p,CvControls c,uint8_t n,ShEvent e){
    Sink *s=arg;(void)n;(void)e;if(s->refuse)return 0;
    s->p=*p;s->c=c;s->count++;return 1;
}
static void equal_plan(const vf_plan *a,const vf_plan *b){
    assert(a->count==b->count&&a->truncated==b->truncated);
    for(unsigned i=0;i<a->count;i++){
        const vf_segment *x=&a->segments[i],*y=&b->segments[i];
        assert(x->phoneme==y->phoneme&&x->stress==y->stress&&
               x->pitch_semitones==y->pitch_semitones&&x->duration_ms==y->duration_ms);
    }
}
static uint64_t audio(const Sink *a,const Sink *b){
    Chimera x,y;cv_init(&x,135u);cv_init(&y,135u);
    assert(cv_controls(&x,a->c)&&cv_controls(&y,b->c));
    assert(cv_start(&x,&a->p)&&cv_start(&y,&b->p));
    uint64_t hash=1469598103934665603ull;unsigned frames=0,nonzero=0;
    while(cv_busy(&x)||cv_busy(&y)){
        assert(cv_busy(&x)==cv_busy(&y));assert(frames++<VF_RATE*60u);
        int16_t v=cv_next(&x);assert(v==cv_next(&y));nonzero+=(v!=0);
        hash^=(uint16_t)v;hash*=1099511628211ull;
    }
    assert(nonzero>64);cv_panic(&x);cv_panic(&y);
    for(unsigned i=0;i<VF_RATE/2u;i++)assert(cv_next(&x)==0&&cv_next(&y)==0);
    return hash;
}
int main(void){
    long page=sysconf(_SC_PAGESIZE);assert(page>VF_TEXT_MAX+1);
    char *map=mmap(NULL,(size_t)page*2u,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    assert(map!=MAP_FAILED);char *end=map+page;
    assert(mprotect(end,(size_t)page,PROT_NONE)==0);
    unsigned byte_refusals=0, renders=0, boundaries=0;uint64_t digest=0;
    vf_plan p,q;char scratch[VF_TEXT_MAX+1u];ShPolicy policy;
    for(unsigned b=0;b<256;b++)if(b<32u||b>126u){
        for(unsigned pos=0;pos<7;pos++){
            char *in=end-7;memcpy(in,"AA1 IY2",7);in[pos]=(char)b;
            for(unsigned mode=0;mode<2;mode++){
                assert(!pop_chimera_plan_bytes(&p,mode,in,7));byte_refusals++;
            }
            for(unsigned mode=POP_HERALD_RULE;mode<=POP_HERALD_PHONEMES;mode++){
                assert(!pop_herald_policy_bytes(&policy,scratch,SH_SPOKEN,57,100,mode,in,7));byte_refusals++;
            }
        }
    }
    for(unsigned mode=0;mode<2;mode++){
        const char *s=mode==POP_TEXT_ASCII?"the voice changes shape":"AA1 SH IY2 UW1 HH";
        size_t n=strlen(s);char *in=end-n;memcpy(in,s,n);
        assert(pop_chimera_plan_bytes(&p,mode,in,n));
        assert((mode==POP_TEXT_ASCII?vf_plan_text(&q,s):vf_plan_phonemes(&q,s))==0);
        equal_plan(&p,&q);memset(in,0,n); /* plan must own its data */
        Sink a={0},b={0};CvControls c={57,100,128,128,35,180,50};
        assert(pop_chimera_submit(&p,c,57,0,copy,&a)==POP_BUSY&&a.count==0);
        a.refuse=1;assert(pop_chimera_submit(&p,c,57,1,copy,&a)==POP_BUSY&&a.count==0);
        a.refuse=0;assert(pop_chimera_submit(&p,c,57,1,copy,&a)==POP_QUEUED&&a.count==1);
        b.p=q;b.c=c;digest^=audio(&a,&b);renders++;
        assert(!pop_chimera_plan_bytes(&p,mode,end,0));
        assert(!pop_chimera_plan_bytes(&p,mode,end,VF_TEXT_MAX+1u));
        memset(end-VF_TEXT_MAX,' ',VF_TEXT_MAX);memcpy(end-VF_TEXT_MAX,s,n);
        assert(pop_chimera_plan_bytes(&p,mode,end-VF_TEXT_MAX,VF_TEXT_MAX));
        equal_plan(&p,&q);boundaries+=3;
    }
    for(unsigned style=0;style<SH_STYLE_COUNT;style++)for(unsigned mode=0;mode<=POP_HERALD_PHONEMES;mode++){
        if(style==SH_ABSTRACT&&mode==POP_HERALD_RULE)continue;
        const char *s=mode==POP_HERALD_RULE?"$s $e. $u. $c.":mode==POP_HERALD_PHONEMES?"AA1 SH IY2 UW1 HH":"";
        size_t n=strlen(s);char *in=end-n;memcpy(in,s,n);
        ShPolicy ref={(uint8_t)style,57,100,mode==POP_HERALD_RULE?s:NULL,mode==POP_HERALD_PHONEMES?s:NULL};
        assert(pop_herald_policy_bytes(&policy,scratch,style,57,100,mode,in,n));
        memset(in,0,n); /* copied scratch not caller buffer */
        ShContext a,b;sh_init(&a);sh_init(&b);ShEvent e={SH_VERSION,2,SH_SIGNAL,3,2,41,0};
        Sink x={0},y={0};
        assert(pop_herald_submit(&a,&e,&policy,57,0,copy,&x)==POP_BUSY&&!a.seen[2]);
        x.refuse=1;assert(pop_herald_submit(&a,&e,&policy,57,1,copy,&x)==POP_BUSY&&!a.seen[2]);
        x.refuse=0;assert(pop_herald_submit(&a,&e,&policy,57,1,copy,&x)==POP_QUEUED&&x.count==1);
        assert(sh_plan(&b,&e,&ref,&y.p,&y.c)==SH_PLANNED);
        equal_plan(&x.p,&y.p);assert(a.last[2].revision==b.last[2].revision&&a.active[2]);
        digest=digest*1099511628211ull^audio(&x,&y);renders++;
        e.revision++;assert(pop_herald_submit(&a,&e,&policy,57,1,copy,&x)==POP_SUPPRESSED&&x.count==1);
    }
    memset(end-SH_RULE_MAX,' ',SH_RULE_MAX);memcpy(end-SH_RULE_MAX+1,"$s",2);
    assert(pop_herald_policy_bytes(&policy,scratch,SH_SPOKEN,57,100,POP_HERALD_RULE,end-SH_RULE_MAX+1,SH_RULE_MAX-1));
    assert(!pop_herald_policy_bytes(&policy,scratch,SH_SPOKEN,57,100,POP_HERALD_RULE,end,SH_RULE_MAX));
    assert(!pop_herald_policy_bytes(&policy,scratch,SH_SPOKEN,57,100,POP_HERALD_RULE,end,0));
    assert(!pop_herald_policy_bytes(&policy,scratch,SH_ABSTRACT,57,100,POP_HERALD_RULE,end,2));
    for(unsigned b=32;b<=126;b++){
        end[-2]='$';end[-1]=(char)b;
        int expected=b=='s'||b=='e'||b=='u'||b=='c';
        assert(pop_herald_policy_bytes(&policy,scratch,SH_SPOKEN,57,100,POP_HERALD_RULE,end-2,2)==expected);
        boundaries++;
    }
    end[-1]='$';assert(!pop_herald_policy_bytes(&policy,scratch,SH_SPOKEN,57,100,POP_HERALD_RULE,end-1,1));boundaries+=5;
    assert(munmap(map,(size_t)page*2u)==0);
    printf("QA037 PASS byte_refusals=%u boundary_cases=%u matched_pcm_pairs=%u digest=%016llx\n",byte_refusals,boundaries,renders,(unsigned long long)digest);
    return 0;
}
