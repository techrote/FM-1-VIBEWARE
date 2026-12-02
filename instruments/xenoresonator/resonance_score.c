/* Editable native Xenoresonator score. No target ABI or transport contract. */
#include "sustained_contact.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAX_EVENTS 1024u
#define MAX_MS 120000u
#define TAIL_MS 300u
#define FRAMES_MS (XENO_RATE/1000u)
#define BLOCK 256u
typedef struct { unsigned ms,op; int a,b,c; } Event;
typedef struct { unsigned seed,material,ms,n; Event e[MAX_EVENTS]; } Score;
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
static int valid(const long long *v){
    long long a=v[2],b=v[3],c=v[4];
    switch(v[1]){
    case 0:return between(a,0,127)&&between(b,0,127)&&between(c,0,127); /* macros */
    case 1:return between(a,36,84)&&between(b,1,127)&&!c; /* strike */
    case 2:case 6:return !a&&!b&&!c; /* release / panic */
    case 3:return between(a,0,3)&&!b&&!c; /* material */
    case 4:return between(a,-12,12)&&!b&&!c; /* interval */
    case 5:return between(a,0,1)&&between(b,0,32768)&&!c; /* contact */
    case 7:return between(a,0,1)&&between(b,0,127)&&!c; /* sustained contact */
    default:return 0;
    }
}
static int load(FILE *f,Score *s){
    long long v[5];int r;
    do{r=row(f,v,3);}while(r==2);
    if(r!=1||v[0]<0||v[0]>UINT32_MAX||!between(v[1],0,3)||!between(v[2],1,MAX_MS))return 0;
    s->seed=(unsigned)v[0];s->material=(unsigned)v[1];s->ms=(unsigned)v[2];s->n=0;
    while((r=row(f,v,5))!=0){
        if(r==2)continue;
        if(r!=1||s->n==MAX_EVENTS||v[0]<0||v[0]>=s->ms||!valid(v)||
           (s->n&&v[0]<s->e[s->n-1].ms))return 0;
        s->e[s->n++]=(Event){(unsigned)v[0],(unsigned)v[1],(int)v[2],(int)v[3],(int)v[4]};
    }
    return 1;
}
static void event(XenoContact *contact,const Event *e){
    XenoPrepared *p=&contact->prepared;
    switch(e->op){
    case 0:xeno_controls(&p->core,e->a,e->b,e->c);break;
    case 1:xeno_prepared_strike(p,e->a,e->b);break;
    case 2:xeno_release(&p->core);break;
    case 3:(void)xeno_prepared_material(p,e->a);break;
    case 4:(void)xeno_prepared_interval(p,e->a);break;
    case 5:(void)xeno_prepared_touch(p,e->a,e->b);break;
    case 6:xeno_panic(&p->core);break;
    case 7:(void)xeno_contact_set(contact,e->a,e->b);break;
    }
}
static void put16(FILE *f,unsigned v){fputc((int)(v&255u),f);fputc((int)((v>>8)&255u),f);}
static void put32(FILE *f,unsigned v){put16(f,v);put16(f,v>>16);}
static int render(FILE *f,const Score *s,unsigned chunk){
    unsigned end=s->ms*FRAMES_MS,total=end+TAIL_MS*FRAMES_MS,bytes=total*2u;
    fwrite("RIFF",1,4,f);put32(f,36+bytes);fwrite("WAVEfmt ",1,8,f);put32(f,16);
    put16(f,1);put16(f,1);put32(f,XENO_RATE);put32(f,2*XENO_RATE);put16(f,2);put16(f,16);
    fwrite("data",1,4,f);put32(f,bytes);
    XenoContact p; xeno_contact_reset(&p,s->seed,s->material);
    unsigned i=0,pos=0,peak=0;uint64_t energy=0;int16_t buf[BLOCK];
    while(pos<total){
        while(i<s->n&&s->e[i].ms*FRAMES_MS==pos)event(&p,&s->e[i++]);
        if(pos==end)xeno_panic(&p.prepared.core);
        unsigned next=i<s->n?s->e[i].ms*FRAMES_MS:pos<end?end:total;
        unsigned n=next-pos;if(n>chunk)n=chunk;
        xeno_contact_render(&p,buf,n);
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
    if(argc<3||argc>4){fprintf(stderr,"usage: resonance_score SCORE NEW.wav [chunk 1..256]\n");return 2;}
    unsigned chunk=BLOCK;
    if(argc==4){char *end;errno=0;long v=strtol(argv[3],&end,10);if(errno||end==argv[3]||*end||!between(v,1,BLOCK))return 2;chunk=(unsigned)v;}
    FILE *f=fopen(argv[1],"rb");if(!f){perror(argv[1]);return 1;}
    Score s;int ok=load(f,&s);if(fclose(f)||!ok){fprintf(stderr,"invalid score\n");return 2;}
    f=fopen(argv[2],"wbx");if(!f){perror(argv[2]);return 1;}
    ok=render(f,&s,chunk);if(fclose(f)||!ok){fprintf(stderr,"render or write failed; output may be incomplete\n");return 1;}
    return 0;
}
