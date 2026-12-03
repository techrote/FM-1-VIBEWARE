/* SYNTH #3: host-only performance automation on the admitted four-voice core.
 * Build with -I instruments/xenoresonator-performance and its xeno.c.
 * Score header: seed material duration_ms voices. Event: ms op slot a b c.
 * 0 note-on (a=note,b=velocity), 1 note-off, 2 pedal, 3 panic (slot=-1).
 * 4 material, 5 interval, 6 body/contact, 7 excitation/damping/coupling,
 * 8 body/touch Q15, 9 bridge gain (slot=-1), 10 pan (0..256, explicit slot).
 * Last CLI arg scales authored bridge gain 0..100 percent for ablation.
 * Local score format only; no wire or target ABI. */
#include "resonant_bridge.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#define LIMIT 1024u
#define MS_LIMIT 120000u
#define FMS (XENO_RATE/1000u)
#define TAIL (XENO_RATE/10u*3u)
typedef struct { unsigned ms; int op,slot,a,b,c; } Event;
typedef struct { uint32_t seed; unsigned material,ms,count,n; Event e[LIMIT]; } Score;
typedef struct { XenoBridge core; uint16_t pan[4],target[4]; unsigned scale; } Player;
static int range(long long x,long long lo,long long hi){return x>=lo&&x<=hi;}
static int row(FILE *f,long long *v,unsigned n){
    char line[192]; unsigned len=0; int ch;
    while((ch=fgetc(f))!=EOF&&ch!='\n'){
        if(!ch||len==sizeof line-1)return -1;
        line[len++]=(char)ch;
    }
    if(ch==EOF&&ferror(f))return -1;
    if(ch==EOF&&!len)return 0;
    line[len]=0;char *p=line;
    while(*p==' '||*p=='\t'||*p=='\r')p++;
    if(!*p||*p=='#')return 2;
    for(unsigned i=0;i<n;i++){
        char *end;errno=0;v[i]=strtoll(p,&end,10);
        if(errno||end==p)return -1;
        p=end;if(i+1<n&&*p!=' '&&*p!='\t')return -1;
    }
    while(*p==' '||*p=='\t'||*p=='\r')p++;
    return !*p||*p=='#'?1:-1;
}
static int event(Player *p,const Event *e){
    int a=e->a,b=e->b,c=e->c,s=e->slot;
    XenoBridge *k=&p->core;
    if(e->op<=3||e->op==9){if(s!=-1||c)return 0;}
    switch(e->op){
    case 0:return xb_on(k,(unsigned)a,(unsigned)b);
    case 1:return !b&&xb_off(k,(unsigned)a);
    case 2:return !b&&xb_pedal(k,(unsigned)a);
    case 3:return !a&&!b&&xb_panic(k);
    case 4:return xb_prepare(k,s,3,a,b,c);
    case 5:return xb_prepare(k,s,4,a,b,c);
    case 6:return xb_prepare(k,s,7,a,b,c);
    case 7:return xb_prepare(k,s,0,a,b,c);
    case 8:return xb_prepare(k,s,5,a,b,c);
    case 9:return !b&&range(a,0,127)&&xb_set(k,1,(unsigned)a*p->scale/100u);
    case 10:
        if(s<0||s>=(int)k->keys.ensemble.count||!range(a,0,256)||b||c)return 0;
        p->target[s]=(uint16_t)a;return 1;
    default:return 0;
    }
}
static int reset(Player *p,const Score *s,unsigned scale){
    if(!xb_reset(&p->core,s->seed,s->material,s->count))return 0;
    p->scale=scale;
    for(unsigned i=0;i<4;i++)p->pan[i]=p->target[i]=128;
    return xb_set(&p->core,1,0);
}
static int load(FILE *f,Score *s,unsigned scale){
    long long v[6];int r;Player p;
    do{r=row(f,v,4);}while(r==2);
    if(r!=1||!range(v[0],0,UINT32_MAX)||!range(v[1],0,3)||!range(v[2],1,MS_LIMIT)||!range(v[3],1,4))return 0;
    s->seed=(uint32_t)v[0];s->material=(unsigned)v[1];s->ms=(unsigned)v[2];s->count=(unsigned)v[3];s->n=0;
    if(!reset(&p,s,scale))return 0;
    while((r=row(f,v,6))!=0){
        if(r==2)continue;
        if(r!=1||s->n==LIMIT||!range(v[0],0,s->ms-1)||!range(v[1],0,10)||!range(v[2],-1,s->count-1)||
           !range(v[3],-12,32768)||!range(v[4],0,32768)||!range(v[5],0,127)||(s->n&&v[0]<s->e[s->n-1].ms))return 0;
        Event e={(unsigned)v[0],(int)v[1],(int)v[2],(int)v[3],(int)v[4],(int)v[5]};
        if(!event(&p,&e))return 0;
        s->e[s->n++]=e;
    }
    return s->n>0;
}
static void u16(FILE *f,unsigned v){fputc((int)(v&255u),f);fputc((int)((v>>8)&255u),f);}
static void u32(FILE *f,unsigned v){u16(f,v);u16(f,v>>16);}
static int render(FILE *f,const Score *s,unsigned scale){
    Player p;if(!reset(&p,s,scale))return 0;
    unsigned end=s->ms*FMS,total=end+TAIL,bytes=total*4u,i=0,peak=0;
    fwrite("RIFF",1,4,f);u32(f,36+bytes);fwrite("WAVEfmt ",1,8,f);u32(f,16);
    u16(f,1);u16(f,2);u32(f,XENO_RATE);u32(f,4*XENO_RATE);u16(f,4);u16(f,16);
    fwrite("data",1,4,f);u32(f,bytes);
    for(unsigned pos=0;pos<total;pos++){
        while(i<s->n&&s->e[i].ms*FMS==pos)if(!event(&p,&s->e[i++]))return 0;
        if(pos==end&&!xb_panic(&p.core))return 0;
        int16_t mono;if(!xb_render(&p.core,&mono,1))return 0;
        int32_t l=0;
        for(unsigned j=0;j<s->count;j++){
            if(p.pan[j]<p.target[j])p.pan[j]++;
            else if(p.pan[j]>p.target[j])p.pan[j]--;
            l+=(int32_t)p.core.last[j]*(256-(int32_t)p.pan[j]);
        }
        l/=(int32_t)(256*s->count);int32_t r=(int32_t)mono-l;
        if(!range(l,-32768,32767)||!range(r,-32768,32767)||(pos>=end&&(l||r)))return 0;
        unsigned a=(unsigned)abs((int)l),b=(unsigned)abs((int)r);
        if(a>peak)peak=a;
        if(b>peak)peak=b;
        u16(f,(uint16_t)l);u16(f,(uint16_t)r);
        if(ferror(f))return 0;
    }
    printf("frames=%u events=%u peak=%u state=%zu\n",total,s->n,peak,sizeof p);return 1;
}
int main(int argc,char **argv){
    if(argc!=4){fprintf(stderr,"usage: performance_score SCORE NEW.wav BRIDGE_PERCENT\n");return 2;}
    char *end;errno=0;long scale=strtol(argv[3],&end,10);
    if(errno||end==argv[3]||*end||!range(scale,0,100))return 2;
    FILE *f=fopen(argv[1],"rb");if(!f)return 1;
    Score s;int ok=load(f,&s,(unsigned)scale);
    if(fclose(f)||!ok){fprintf(stderr,"invalid score\n");return 2;}
    f=fopen(argv[2],"wbx");if(!f)return 1;
    ok=render(f,&s,(unsigned)scale);
    if(fclose(f)||!ok){fprintf(stderr,"render failed; incomplete output possible\n");return 1;}
    return 0;
}
