#include "reservoir.h"
#include <stdio.h>
static void le16(FILE *f,unsigned n){fputc((int)(n&255u),f);fputc((int)((n>>8)&255u),f);}
static void le32(FILE *f,uint32_t n){le16(f,n);le16(f,n>>16);}
int main(int argc,char **argv){
    if(argc!=2){fprintf(stderr,"usage: reservoir-render audition.wav\n");return 2;}
    FILE *f=fopen(argv[1],"wb");if(!f)return 1;const uint32_t frames=RESERVOIR_RATE*48u;
    fwrite("RIFF",1,4,f);le32(f,frames*2u+36u);fwrite("WAVEfmt ",1,8,f);le32(f,16);
    le16(f,1);le16(f,1);le32(f,RESERVOIR_RATE);le32(f,RESERVOIR_RATE*2u);le16(f,2);le16(f,16);
    fwrite("data",1,4,f);le32(f,frames*2u);Reservoir s;int16_t pcm[240];
    for(unsigned block=0;block<4800u;++block){
        unsigned within=block%800u;
        if(!within){reservoir_reset(&s,0x537e11u,block/800u);reservoir_note_on(&s,48,100);}
        if(within==180u)reservoir_controls(&s,100,0,110);
        if(within==320u)reservoir_controls(&s,80,112,80);
        if(within==480u)reservoir_perturb(&s,127);
        if(within==570u)reservoir_freeze(&s,1);
        if(within==620u)reservoir_freeze(&s,0);
        if(within==680u)reservoir_note_off(&s,48);
        if(within==790u)reservoir_panic(&s);
        reservoir_render(&s,pcm,240);for(unsigned i=0;i<240u;++i)le16(f,(uint16_t)pcm[i]);
    }
    if(ferror(f)){fclose(f);return 1;}return fclose(f)!=0;
}
