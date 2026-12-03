/* Explicit-slot ensemble score, derived from frozen #99 native score. */
#include "resonant_ensemble.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAX_EVENTS 1024u
#define MAX_MS 120000u
#define TAIL_MS 300u
#define FRAMES_MS (XENO_RATE/1000u)
#define BLOCK 256u
typedef struct { unsigned ms,op; int slot,a,b,c; } Event;
typedef struct { unsigned seed,material,ms,n,count; Event e[MAX_EVENTS]; } Score;
/* Fixed-size line reader, explicit embedded-NUL and long-line rejection. */
static int row(FILE *f,long long *v,unsigned n){
    char line[192]; unsigned len=0; int ch;
    while((ch=fgetc(f))!=EOF&&ch!='\n'){
        if(ch==0||len==sizeof line-1)return -1;
        line[len++]=(char)ch;
    }
    if(ch==EOF&&ferror(f))return -1;
    if(ch==EOF&&!len)return 0;
    line[len]=0; char *p=line;
    while(*p==' '||*p=='\t'||*p=='\r')p++;
    if(!*p||*p=='#')return 2;
    for(unsigned i=0;i<n;i++){
        char *end;errno=0;v[i]=strtoll(p,&end,10);
        if(errno||end==p)return -1;
        p=end;
        if(i+1<n&&*p!=' '&&*p!='\t')return -1;
    }
    while(*p==' '||*p=='\t'||*p=='\r')p++;
    return !*p||*p=='#'?1:-1;
}
static int between(long long x,int lo,int hi){return x>=lo&&x<=hi;}
static int load(FILE *f,Score *s){
    long long v[6];int r;
    do{r=row(f,v,4);}while(r==2);
    if(r!=1||v[0]<0||v[0]>UINT32_MAX||!between(v[1],0,3)||!between(v[2],1,MAX_MS)||!between(v[3],1,XENO_ENSEMBLE_MAX))return 0;
    s->seed=(unsigned)v[0];s->material=(unsigned)v[1];s->ms=(unsigned)v[2];s->count=(unsigned)v[3];s->n=0;
    while((r=row(f,v,6))!=0){
        if(r==2)continue;
        if(r!=1||s->n==MAX_EVENTS||v[0]<0||v[0]>=s->ms||!between(v[1],-1,(int)s->count-1)||
           !between(v[2],0,7)||!between(v[3],-12,32768)||!between(v[4],0,32768)||!between(v[5],0,127)||
           (v[1]==-1&&v[2]==1)||!xeno_ensemble_valid((int)v[2],(int)v[3],(int)v[4],(int)v[5])||
           (s->n&&v[0]<s->e[s->n-1].ms))return 0;
        s->e[s->n++]=(Event){(unsigned)v[0],(unsigned)v[2],(int)v[1],(int)v[3],(int)v[4],(int)v[5]};
    }
    return 1;
}
static void put16(FILE *f,unsigned v){fputc((int)(v&255u),f);fputc((int)((v>>8)&255u),f);}
static void put32(FILE *f,unsigned v){put16(f,v);put16(f,v>>16);}
static int render(FILE *f,const Score *s,unsigned chunk){
    unsigned end=s->ms*FRAMES_MS,total=end+TAIL_MS*FRAMES_MS,bytes=total*2u;
    fwrite("RIFF",1,4,f);put32(f,36+bytes);fwrite("WAVEfmt ",1,8,f);put32(f,16);
    put16(f,1);put16(f,1);put32(f,XENO_RATE);put32(f,2*XENO_RATE);put16(f,2);put16(f,16);
    fwrite("data",1,4,f);put32(f,bytes);
    XenoEnsemble p; if(!xeno_ensemble_reset(&p,s->seed,s->material,s->count))return 0;
    unsigned i=0,pos=0,peak=0;uint64_t energy=0;int16_t buf[BLOCK];
    while(pos<total){
        while(i<s->n&&s->e[i].ms*FRAMES_MS==pos){const Event *e=&s->e[i++];if(!xeno_ensemble_event(&p,e->slot,(int)e->op,e->a,e->b,e->c))return 0;}
        if(pos==end&&!xeno_ensemble_event(&p,-1,6,0,0,0))return 0;
        unsigned next=i<s->n?s->e[i].ms*FRAMES_MS:pos<end?end:total;
        unsigned n=next-pos;if(n>chunk)n=chunk;
        if(!xeno_ensemble_render(&p,buf,n))return 0;
        for(unsigned j=0;j<n;j++){
            unsigned a=(unsigned)abs(buf[j]);if(a>peak)peak=a;energy+=(uint64_t)a*a;
            if(pos>=end&&a)return 0;
            put16(f,(uint16_t)buf[j]);
        }
        if(ferror(f))return 0;
        pos+=n;
    }
    printf("frames=%u events=%u peak=%u energy=%llu\n",total,s->n,peak,(unsigned long long)energy);
    return 1;
}
int main(int argc,char **argv){
    if(argc<3||argc>4){fprintf(stderr,"usage: ensemble_score SCORE NEW.wav [chunk 1..256]\n");return 2;}
    unsigned chunk=BLOCK;
    if(argc==4){char *end;errno=0;long v=strtol(argv[3],&end,10);if(errno||end==argv[3]||*end||!between(v,1,BLOCK))return 2;chunk=(unsigned)v;}
    FILE *f=fopen(argv[1],"rb");if(!f){perror(argv[1]);return 1;}
    Score s;int ok=load(f,&s);if(fclose(f)||!ok){fprintf(stderr,"invalid score\n");return 2;}
    f=fopen(argv[2],"wbx");if(!f){perror(argv[2]);return 1;}
    ok=render(f,&s,chunk);if(fclose(f)||!ok){fprintf(stderr,"render or write failed; output may be incomplete\n");return 1;}
    return 0;
}
