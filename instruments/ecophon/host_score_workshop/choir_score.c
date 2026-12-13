/* Editable Ecophon performance renderer. Host only, serialized audio owner.
 * Header: seed preset blocks (100 ms each, excluding terminal mute).
 * Events: block fertility sharing pressure target strength contraction width.
 * First event at block zero, strictly increasing, max 256 events / 6000 blocks.
 * Every event replaces the full request; width uses the core's normal slew.
 */
#include "patch_choir.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#define MAX_EVENTS 256u
#define MAX_BLOCKS 6000u
#define BLOCK 2400u

typedef struct { unsigned block, width; EcoTendingRequest q; } Event;
typedef struct { uint32_t seed; unsigned preset, blocks, count; Event events[MAX_EVENTS]; } Score;

/* Strict decimal fields; require newline, bound line length and reject overflow. */
static int fields(FILE *f, uint32_t *v, unsigned n) {
    char line[160];
    if (!fgets(line, sizeof line, f)) return ferror(f) ? -1 : 0;
    if (!strchr(line, '\n')) return -1;
    const char *p=line;
    for (unsigned i=0;i<n;++i) {
        while (*p==' '||*p=='\t') ++p;
        if (*p<'0'||*p>'9') return -1;
        uint32_t x=0;
        do { unsigned d=(unsigned)(*p++-'0');
            if (x>(UINT32_MAX-d)/10u) return -1;
            x=x*10u+d;
        } while (*p>='0'&&*p<='9');
        v[i]=x;
        if (i+1<n && *p!=' ' && *p!='\t') return -1;
    }
    while (*p==' '||*p=='\t'||*p=='\r') ++p;
    return *p=='\n' ? 1 : -1;
}
static int read_score(FILE *f, Score *s) {
    uint32_t v[8];
    if (fields(f,v,3)!=1||v[1]>2u||!v[2]||v[2]>MAX_BLOCKS) return 0;
    s->seed=v[0];s->preset=v[1];s->blocks=v[2];s->count=0;
    int rc;
    while ((rc=fields(f,v,8))==1) {
        if (s->count==MAX_EVENTS||v[0]>=s->blocks||v[1]>255u||v[2]>255u||v[3]>255u||v[4]>ECO_AGENTS||v[5]>100u||v[6]>1u||v[7]>256u) return 0;
        if (s->count ? v[0]<=s->events[s->count-1].block : v[0]!=0) return 0;
        s->events[s->count++]=(Event){v[0],v[7],{v[1],v[2],v[3],v[4],v[5],v[6]}};
    }
    return rc==0&&s->count!=0;
}
static void le(unsigned char *p,uint32_t x,unsigned n){while(n--){*p++=(unsigned char)x;x>>=8;}}
static int header(FILE *f,unsigned frames){
    unsigned char h[44]={0};memcpy(h,"RIFF",4);le(h+4,36u+frames*4u,4);memcpy(h+8,"WAVEfmt ",8);
    le(h+16,16,4);le(h+20,1,2);le(h+22,2,2);le(h+24,ECO_RATE,4);le(h+28,ECO_RATE*4u,4);le(h+32,4,2);le(h+34,16,2);memcpy(h+36,"data",4);le(h+40,frames*4u,4);
    return fwrite(h,1,sizeof h,f)==sizeof h;
}
static int render(FILE *f,const Score *s){
    EcoChoir c;unsigned next=0;
    if(!choir_reset(&c,s->seed,s->preset,s->events[0].q,s->events[0].width)||!header(f,(s->blocks+1)*BLOCK))return 0;
    for(unsigned b=0;b<=s->blocks;++b){
        if(b==s->blocks)et_mute(&c.tending,1);
        else if(next<s->count&&s->events[next].block==b){
            const Event *e=&s->events[next++];if(!et_offer(&c.tending,e->q)||!choir_width(&c,e->width))return 0;
        }
        for(unsigned off=0;off<BLOCK;){
            unsigned n=BLOCK-off;if(n>128u)n=128u;
            int16_t pcm[256];unsigned char bytes[512];choir_render(&c,pcm,n);
            for(unsigned i=0;i<n*2u;++i){if(b==s->blocks&&pcm[i]!=0)return 0;le(bytes+2*i,(uint16_t)pcm[i],2);}
            if(fwrite(bytes,4,n,f)!=n)return 0;
            off+=n;
        }
    }
    return next==s->count;
}
int main(int argc,char **argv){
    if(argc!=3){fprintf(stderr,"usage: choir_score SCORE.txt OUTPUT.wav\n");return 2;}
    FILE *in=fopen(argv[1],"rb");Score s;if(!in){perror("score");return 2;}
    int first=fgetc(in), prefix_ok; if(first==0xef) prefix_ok=fgetc(in)==0xbb && fgetc(in)==0xbf; else prefix_ok=first!=EOF && ungetc(first,in)!=EOF; int valid=prefix_ok&&read_score(in,&s);if(fclose(in)!=0)valid=0;
    if(!valid){fprintf(stderr,"invalid score; no output created\n");return 2;}
    FILE *out=fopen(argv[2],"wbx");if(!out){perror("output (must not exist)");return 2;}
    int ok=render(out,&s);if(fclose(out)!=0)ok=0;
    if(!ok){remove(argv[2]);fprintf(stderr,"render failed\n");return 1;}
    printf("Rendered %u events, %u stereo frames including terminal mute\n",s.count,(s.blocks+1)*BLOCK);return 0;
}
