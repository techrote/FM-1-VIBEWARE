/* Matched musical trajectory, pinned original/corrected Orbit cores.
 * The old symbols are renamed at compilation; no changes to either core. */
#include "orbit.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void old_reset(Orbit*,unsigned); void old_xy(Orbit*,unsigned,unsigned);
void old_gate(Orbit*,unsigned); void old_panic(Orbit*);
void old_render(Orbit*,int16_t*,size_t);
#define BLOCK 240u
#define BLOCKS 1200u
static int16_t old_pcm[BLOCK*BLOCKS],new_pcm[BLOCK*BLOCKS];
static void le16(FILE *f,unsigned v){fputc(v&255,f);fputc((v>>8)&255,f);}
static void le32(FILE *f,unsigned v){le16(f,v);le16(f,v>>16);}
static void write_wav(const char *dir,unsigned p,const char *kind,const int16_t *pcm){
    char path[1024]; int n=snprintf(path,sizeof(path),"%s/grimoire-%u-%s.wav",dir,p,kind);assert(n>0 && (size_t)n<sizeof(path));
    FILE *f=fopen(path,"wbx");assert(f);
    const unsigned frames=BLOCK*BLOCKS;
    fwrite("RIFF",1,4,f);le32(f,36+frames*2);fwrite("WAVEfmt ",1,8,f);le32(f,16);
    le16(f,1);le16(f,1);le32(f,ORBIT_RATE);le32(f,ORBIT_RATE*2);le16(f,2);le16(f,16);
    fwrite("data",1,4,f);le32(f,frames*2);
    for(unsigned i=0;i<frames;i++)le16(f,(uint16_t)pcm[i]);
    assert(!ferror(f));assert(fclose(f)==0);
}
int main(int argc,char **argv){
    assert(argc==2);
    const unsigned notes[]={24,48,72,60,96,72,48,36,108,12,64,84};
    puts("preset,frames,old_peak,new_peak,old_limiter,new_limiter,max_filter_scaled_error,max_pcm_scaled_error,old_squares,new_squares");
    for(unsigned p=0;p<3;p++){
        Orbit a,b;old_reset(&a,p);orbit_reset(&b,p);
        unsigned maxa=0,maxb=0,clipa=0,clipb=0,ef=0,ep=0;
        unsigned long long sa=0,sb=0;
        const int num=p==1?9:3,den=p==1?16:4;
        for(unsigned k=0;k<BLOCKS;k++){
            if(k<1100){
                unsigned x=notes[(k/80+p)%12],y=(k/5*13+p*17)%128;
                /* Hold the third phrase at maximum material, then sparse low-depth notes. */
                if(k>=320&&k<640)y=127;
                if(k>=800&&k<1000)y=0;
                old_xy(&a,x,y);orbit_xy(&b,x,y);
                unsigned on=(k%160<130);old_gate(&a,on);orbit_gate(&b,on);
            }else if(k==1100){old_panic(&a);orbit_panic(&b);}
            for(unsigned j=0;j<BLOCK;j++){
                unsigned i=k*BLOCK+j;
                old_render(&a,old_pcm+i,1);orbit_render(&b,new_pcm+i,1);
                assert(!memcmp(a.phase,b.phase,sizeof(a.phase)) && a.env==b.env && a.ticks==b.ticks && a.gate==b.gate && a.x==b.x && a.y==b.y && a.preset==b.preset);
                /* Compare against the legacy UNCLAMPED filter, not clipped output. */
                int scaled=a.low*num/den;
                unsigned f=(unsigned)abs(b.low-scaled);
                int expected=scaled*(int)a.env/32768;
                unsigned e=(unsigned)abs(new_pcm[i]-expected);
                if(f>ef)ef=f;
                if(e>ep)ep=e;
                assert(f<=32 && e<=33);
                unsigned pa=(unsigned)abs(old_pcm[i]),pb=(unsigned)abs(new_pcm[i]);
                if(pa>maxa)maxa=pa;
                if(pb>maxb)maxb=pb;
                clipa+=pa==28000;clipb+=pb==28000;
                sa+=(unsigned long long)pa*pa;sb+=(unsigned long long)pb*pb;
                if(k>=1100)assert(!pa&&!pb);
            }
        }
        assert(maxa>1000 && maxb>1000 && clipb==0);
        write_wav(argv[1],p,"legacy",old_pcm);write_wav(argv[1],p,"corrected",new_pcm);
        printf("%u,%u,%u,%u,%u,%u,%u,%u,%llu,%llu\n",p,BLOCK*BLOCKS,maxa,maxb,clipa,clipb,ef,ep,sa,sb);
    }
}
