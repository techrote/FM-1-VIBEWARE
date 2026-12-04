#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
int live_reset(uint32_t,unsigned);int live_event(int,int,int,int,int);int live_render(unsigned);int16_t *live_pcm(void);unsigned live_level(unsigned,unsigned);unsigned live_note(unsigned);unsigned live_state(unsigned);
static void event(int op,int slot,int a,int b,int c){assert(live_event(op,slot,a,b,c));}
static void lifecycle(void){
    assert(!live_render(1)); assert(!live_event(0,-1,60,100,0));
    assert(!live_reset(1,4)); assert(live_reset(123,2));
    assert(!live_render(129)); assert(!live_event(11,-1,2049,0,0)); assert(!live_event(10,4,256,0,0));assert(!live_event(0,-1,-1,90,0));assert(!live_event(7,-1,127,128,0));
    event(0,-1,60,100,0); assert(live_note(0)==60&&live_state(0)==3);
    event(2,-1,1,0,0); event(1,-1,60,0,0);assert(live_state(0)==2);
    event(2,-1,0,0,0);assert(live_state(0)==1);
    event(3,-1,0,0,0);assert(live_render(128));for(int i=0;i<256;i++)assert(!live_pcm()[i]);
    for(unsigned i=0;i<4;i++)assert(!live_note(i)&&!live_state(i)&&!live_level(i,0));
    assert(live_reset(42,0));event(9,-1,127,0,0);event(7,-1,127,0,127);event(6,-1,0,127,0);event(6,-1,1,127,0);event(11,-1,2048,0,0);
    for(unsigned i=0;i<1000;i++){event(0,-1,36+i%49,127,0);assert(live_render(128));event(1,-1,36+i%49,0,0);}
    event(3,-1,0,0,0);assert(live_render(128));for(int i=0;i<256;i++)assert(!live_pcm()[i]);
}
/* Fixture reader only; production score parsing is not part of this adapter. */
typedef struct{unsigned ms;int op,slot,a,b,c;} E;
int main(int argc,char **argv){
    if(argc==1){lifecycle();return 0;}assert(argc==4);
    FILE *f=fopen(argv[1],"r");assert(f);unsigned seed,mat,ms,count;char line[256];E ev[1024];unsigned n=0;
    do{assert(fgets(line,sizeof line,f));}while(line[0]=='#');assert(sscanf(line,"%u%u%u%u",&seed,&mat,&ms,&count)==4&&count==4);
    while(fgets(line,sizeof line,f)){if(line[0]=='#'||line[0]=='\n')continue;assert(n<1024&&sscanf(line,"%u%d%d%d%d%d",&ev[n].ms,&ev[n].op,&ev[n].slot,&ev[n].a,&ev[n].b,&ev[n].c)==6);n++;}fclose(f);
    assert(live_reset(seed,mat));unsigned g=(unsigned)atoi(argv[2]),part=(unsigned)atoi(argv[3]);assert(part&&part<=128);event(11,-1,(int)g,0,0);
    unsigned j=0,total=(ms+300)*24;for(unsigned pos=0;pos<total;){
        while(j<n&&ev[j].ms*24==pos){E *e=&ev[j++];event(e->op,e->slot,e->a,e->b,e->c);}
        if(pos==ms*24)event(3,-1,0,0,0);
        unsigned k=total-pos;if(k>part)k=part;if(j<n&&k>ev[j].ms*24-pos)k=ev[j].ms*24-pos;if(pos<ms*24&&k>ms*24-pos)k=ms*24-pos;
        assert(k&&live_render(k));assert(fwrite(live_pcm(),sizeof(int16_t),2*k,stdout)==2*k);pos+=k;
    }return 0;
}
