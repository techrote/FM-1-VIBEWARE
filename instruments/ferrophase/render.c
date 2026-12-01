#include "ferrophase.h"
#include <stdio.h>
static void le16(FILE *f,unsigned n){fputc((int)(n&255u),f);fputc((int)((n>>8)&255u),f);}
static void le32(FILE *f,uint32_t n){le16(f,n);le16(f,n>>16);}
int main(int argc,char **argv) {
    if(argc!=2){fprintf(stderr,"usage: ferro-render audition.wav\n");return 2;}
    FILE *f=fopen(argv[1],"wb");if(!f)return 1;
    const uint32_t frames=FERRO_RATE*36u;
    fwrite("RIFF",1,4,f);le32(f,frames*2u+36u);fwrite("WAVEfmt ",1,8,f);le32(f,16);
    le16(f,1);le16(f,1);le32(f,FERRO_RATE);le32(f,FERRO_RATE*2u);le16(f,2);le16(f,16);
    fwrite("data",1,4,f);le32(f,frames*2u);
    Ferro s;int16_t pcm[240];ferro_reset(&s,0xfee1dead,0);
    for(unsigned block=0;block<3600u;++block) {
        unsigned within=block%600u;
        if(!within){ferro_reset(&s,0xfee1dead,block/600u);ferro_note_on(&s,48,100);}
        if(within==150u)ferro_controls(&s,100,40,80);
        if(within==300u)ferro_controls(&s,28,104,112);
        if(within==400u)ferro_freeze(&s,1);
        if(within==450u){ferro_freeze(&s,0);ferro_perturb(&s,100);}
        if(within==500u)ferro_note_off(&s,48);
        if(within==590u)ferro_panic(&s);
        ferro_render(&s,pcm,240);
        for(unsigned i=0;i<240u;++i)le16(f,(uint16_t)pcm[i]);
    }
    if(ferror(f)){fclose(f);return 1;}return fclose(f)!=0;
}
