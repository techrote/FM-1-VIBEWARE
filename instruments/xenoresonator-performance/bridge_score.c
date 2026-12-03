/* Host score adapter. Reuse the existing bounded text and WAV helpers. */
#define main xeno_explicit_score_main
#include "ensemble_score.c"
#undef main
#include "resonant_bridge.h"
static unsigned smooth=1,bridge=0;
static int score_reset(XenoBridge *s,uint32_t seed,unsigned material,unsigned count){return xb_reset(s,seed,material,count)&&xb_set(s,smooth,bridge);}
/* Header seed material duration_ms voices; rows ms op a b.
 * op 0 note-on (velocity zero releases), 1 note-off, 2 pedal, 3 panic.
 * op 4 slot/material, 5 slot/interval, 6 slot/contact (both bodies).
 * Slot -1 broadcasts preparation; all values checked before rendering. */
static int key_event(XenoBridge *k,int op,int a,int b){
    switch(op){
    case 0:return xb_on(k,(unsigned)a,(unsigned)b);
    case 1:return b==0&&xb_off(k,(unsigned)a);
    case 2:return b==0&&xb_pedal(k,(unsigned)a);
    case 3:return a==0&&b==0&&xb_panic(k);
    case 4:return xb_prepare(k,a,3,b,0,0);
    case 5:return xb_prepare(k,a,4,b,0,0);
    case 6:return xb_prepare(k,a,7,0,b,0)&&xb_prepare(k,a,7,1,b,0);
    default:return 0;
    }
}
static int key_load(FILE *f,Score *s){
    long long v[4];int r;XenoBridge k;
    do{r=row(f,v,4);}while(r==2);
    if(r!=1||v[0]<0||v[0]>UINT32_MAX||!between(v[1],0,3)||!between(v[2],1,MAX_MS)||!between(v[3],1,4))return 0;
    s->seed=(unsigned)v[0];s->material=(unsigned)v[1];s->ms=(unsigned)v[2];s->count=(unsigned)v[3];s->n=0;
    if(!score_reset(&k,s->seed,s->material,s->count))return 0;
    while((r=row(f,v,4))!=0){
        if(r==2)continue;
        if(r!=1||s->n==MAX_EVENTS||v[0]<0||v[0]>=s->ms||!between(v[1],0,6)||!between(v[2],-1,127)||!between(v[3],-12,127)||
           (s->n&&v[0]<s->e[s->n-1].ms)||!key_event(&k,(int)v[1],(int)v[2],(int)v[3]))return 0;
        s->e[s->n++]=(Event){(unsigned)v[0],(unsigned)v[1],0,(int)v[2],(int)v[3],0};
    }
    return 1;
}
static int key_render(FILE *f,const Score *s,unsigned chunk){
    unsigned end=s->ms*FRAMES_MS,total=end+TAIL_MS*FRAMES_MS,bytes=total*2u;
    fwrite("RIFF",1,4,f);put32(f,36+bytes);fwrite("WAVEfmt ",1,8,f);put32(f,16);
    put16(f,1);put16(f,1);put32(f,XENO_RATE);put32(f,2*XENO_RATE);put16(f,2);put16(f,16);
    fwrite("data",1,4,f);put32(f,bytes);
    XenoBridge k;if(!score_reset(&k,s->seed,s->material,s->count))return 0;
    unsigned i=0,pos=0,peak=0;int16_t buf[BLOCK];
    while(pos<total){
        while(i<s->n&&s->e[i].ms*FRAMES_MS==pos){const Event *e=&s->e[i++];if(!key_event(&k,(int)e->op,e->a,e->b))return 0;}
        if(pos==end&&!xb_panic(&k))return 0;
        unsigned next=i<s->n?s->e[i].ms*FRAMES_MS:pos<end?end:total;
        unsigned n=next-pos;if(n>chunk)n=chunk;
        if(!xb_render(&k,buf,n))return 0;
        for(unsigned j=0;j<n;j++){unsigned a=(unsigned)abs(buf[j]);if(a>peak)peak=a;if(pos>=end&&a)return 0;put16(f,(uint16_t)buf[j]);}
        if(ferror(f))return 0;
        pos+=n;
    }
    printf("frames=%u events=%u peak=%u state_bytes=%zu\n",total,s->n,peak,sizeof k);return 1;
}
int main(int argc,char **argv){
    if(argc!=6){fprintf(stderr,"usage: bridge_score SCORE NEW.wav chunk smooth(0|1) bridge(0..127)\n");return 2;}
    char *end;errno=0;long sm=strtol(argv[4],&end,10);if(errno||end==argv[4]||*end||!between(sm,0,1))return 2;
    errno=0;long br=strtol(argv[5],&end,10);if(errno||end==argv[5]||*end||!between(br,0,127))return 2;
    smooth=(unsigned)sm;bridge=(unsigned)br;
    unsigned chunk=BLOCK;
    {char *end;errno=0;long v=strtol(argv[3],&end,10);if(errno||end==argv[3]||*end||!between(v,1,BLOCK))return 2;chunk=(unsigned)v;}
    FILE *f=fopen(argv[1],"rb");if(!f){perror(argv[1]);return 1;}
    Score s;int ok=key_load(f,&s);if(fclose(f)||!ok){fprintf(stderr,"invalid score\n");return 2;}
    f=fopen(argv[2],"wbx");if(!f){perror(argv[2]);return 1;}
    ok=key_render(f,&s,chunk);if(fclose(f)||!ok){fprintf(stderr,"render or write failed; output may be incomplete\n");return 1;}
    return 0;
}
