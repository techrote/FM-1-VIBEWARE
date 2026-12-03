/* Ecophon local offline score consumer. No target/transport ABI. */
#include "resource_route.h"
#include "environment_memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define FRAMES 2400u
#define MAX_BLOCKS 1200u
#define MAX_EVENTS 128u
/* Header: seed preset blocks. Event: block op a b c. See usage below. */
/* op 0=SET f,s,p; 1=CAPTURE slot; 2=RECALL slot; 3=ROUTE patch,amount;
 * ROUTE persists each 100ms block until replaced (amount=0 disables).
 * op 4=PANIC; terminal, cancels recall and routing. */
typedef struct { unsigned block,op,a,b,c; } Event;
typedef struct { unsigned seed,preset,blocks,count; Event e[MAX_EVENTS]; } Score;
static int numbers(const char *p,unsigned *v,unsigned n){
    for(unsigned i=0;i<n;++i){
        while(*p==' '||*p=='\t')++p;
        if(*p<'0'||*p>'9')return 0;
        unsigned x=0;
        do { unsigned d=(unsigned)(*p++-'0');if(x>(UINT32_MAX-d)/10u)return 0;x=x*10u+d; }while(*p>='0'&&*p<='9');
        if(*p!=' '&&*p!='\t'&&*p!='\r'&&*p!='\n'&&*p!='\0')return 0;
        v[i]=x;
    }
    while(*p==' '||*p=='\t'||*p=='\r'||*p=='\n')++p;
    return *p=='\0';
}
/* Bounded binary line read also rejects embedded NUL and oversized lines. */
static int line(FILE *f,char *s,size_t cap){
    size_t n=0;int c;
    while((c=fgetc(f))!=EOF){if(!c||n+1>=cap)return -1;s[n++]=(char)c;if(c=='\n')break;}
    if(ferror(f))return -1;
    s[n]=0;return n?1:0;
}
static int load(FILE *f,Score *s){
    char buf[128];unsigned v[5],valid=0,stopped=0;
    if(line(f,buf,sizeof buf)!=1||!numbers(buf,v,3)||v[1]>2||!v[2]||v[2]>MAX_BLOCKS)return 0;
    s->seed=v[0];s->preset=v[1];s->blocks=v[2];s->count=0;
    int r;
    while((r=line(f,buf,sizeof buf))==1){
        if(s->count==MAX_EVENTS||!numbers(buf,v,5)||v[0]>=s->blocks||v[1]>4||stopped)return 0;
        if(s->count&&v[0]<s->e[s->count-1].block)return 0;
        switch(v[1]){
            case 0: if(v[2]>255||v[3]>255||v[4]>255)return 0;break;
            case 1: case 2:
                if(v[2]>1||v[3]||v[4])return 0;
                if(v[1]==1)valid|=1u<<v[2];else if(!(valid&(1u<<v[2])))return 0;
                break;
            case 3: if(v[2]>=ECO_PATCHES||v[3]>ECO_CAP||v[4])return 0;break;
            case 4: if(v[2]||v[3]||v[4])return 0;stopped=1;break;
        }
        s->e[s->count++]=(Event){v[0],v[1],v[2],v[3],v[4]};
    }
    return r==0;
}
static int le(FILE *f,uint32_t x,unsigned n){while(n--){if(fputc((int)(x&255u),f)==EOF)return 0;x>>=8;}return 1;}
static int tag(FILE *f,const char *s){return fwrite(s,1,4,f)==4;}
static int header(FILE *f,unsigned blocks){unsigned bytes=(blocks+1)*FRAMES*2;
    return tag(f,"RIFF")&&le(f,36+bytes,4)&&tag(f,"WAVE")&&tag(f,"fmt ")&&le(f,16,4)&&le(f,1,2)&&le(f,1,2)&&le(f,ECO_RATE,4)&&le(f,ECO_RATE*2,4)&&le(f,2,2)&&le(f,16,2)&&tag(f,"data")&&le(f,bytes,4);}
static unsigned total(const Eco *e){unsigned n=0;for(unsigned p=0;p<ECO_PATCHES;++p)n+=e->resource[p];return n;}
static int render(const Score *s,FILE *f){
    Eco e;EcoMemory m;unsigned at=0,patch=0,amount=0;
    eco_reset(&e,s->seed,s->preset);eco_memory_init(&m);eco_memory_reset(&m,(EcoEnvironment){e.fertility,e.sharing,e.pressure});
    if(!header(f,s->blocks))return 0;
    puts("block,fertility,sharing,pressure,patch,requested,moved,live,target_live,peak,resource0,resource1,resource2,resource3");
    for(unsigned b=0;b<=s->blocks;++b){
        while(at<s->count&&s->e[at].block==b){const Event *v=&s->e[at++];
            switch(v->op){case 0:if(!eco_memory_manual(&m,v->a,v->b,v->c))return 0;break;
            case 1:if(!eco_memory_capture(&m,v->a))return 0;break;
            case 2:if(!eco_memory_recall(&m,v->a))return 0;break;
            case 3:patch=v->a;amount=v->b;break;
            case 4:eco_memory_stop(&m);eco_mute(&e,1);amount=0;break;}}
        if(b==s->blocks){eco_memory_stop(&m);eco_mute(&e,1);amount=0;}
        EcoEnvironment env=eco_memory_next(&m);eco_controls(&e,env.f,env.s,env.p,0);
        unsigned before=total(&e),moved=eco_resource_route(&e,patch,amount);
        if(total(&e)!=before||moved>amount)return 0;
        int16_t pcm[FRAMES];eco_render(&e,pcm,FRAMES);
        unsigned peak=0,live=0,target=0;
        for(unsigned i=0;i<FRAMES;++i){int32_t v=pcm[i];unsigned a=(unsigned)(v<0?-v:v);if(a>peak)peak=a;if(!le(f,(uint16_t)v,2))return 0;}
        if(e.muted&&peak)return 0;
        for(unsigned i=0;i<ECO_AGENTS;++i)if(e.a[i].alive){++live;if(e.a[i].patch==patch)++target;}
        if(printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",b,(unsigned)env.f,(unsigned)env.s,(unsigned)env.p,patch,amount,moved,live,target,peak,(unsigned)e.resource[0],(unsigned)e.resource[1],(unsigned)e.resource[2],(unsigned)e.resource[3])<0)return 0;
    }
    return at==s->count&&fflush(stdout)==0;
}
int main(int argc,char **argv){
    if(argc!=3){fprintf(stderr,"usage: habitat_score score.txt fresh.wav > trace.csv\nheader: seed preset blocks (1..1200); rows: block op a b c\nops 0 set f s p; 1 capture slot 0 0; 2 recall slot 0 0; 3 route patch amount 0; 4 panic 0 0 0\n");return 2;}
    FILE *in=fopen(argv[1],"rb");if(!in)return 2;
    Score score;int ok=load(in,&score);if(fclose(in)!=0)ok=0;
    if(!ok){fprintf(stderr,"invalid score\n");return 2;}
    FILE *out=fopen(argv[2],"wbx");if(!out){fprintf(stderr,"output unavailable or exists\n");return 2;}
    ok=render(&score,out);if(fclose(out)!=0)ok=0;
    if(!ok){remove(argv[2]);fprintf(stderr,"render failed\n");return 1;}return 0;
}
