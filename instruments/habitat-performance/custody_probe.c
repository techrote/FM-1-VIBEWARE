/* Host-only cross-engine source-custody witness, not a target or listening claim. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
int ht_init(uint32_t,unsigned);
int ht_command(int,int,int,int);
int16_t *ht_render(unsigned);
int ht_finish(void);
int ht_event(int,int);
int ht_info(int);
int ht_state(int);
#define CHECK(x) do { if(!(x)){fprintf(stderr,"failed %s:%d: %s\n",__FILE__,__LINE__,#x);exit(1);} } while(0)
static void cmd(int op,int a,int b,int c){CHECK(ht_command(op,a,b,c));}
static void render(FILE *out,unsigned frames,unsigned chunk){
    while(frames){unsigned n=frames<chunk?frames:chunk;int16_t *p=ht_render(n);CHECK(p);CHECK(fwrite(p,sizeof *p,5*n,out)==5*n);frames-=n;}
}
int main(int argc,char **argv){
    CHECK(argc==5); unsigned preset=(unsigned)atoi(argv[1]),gain=(unsigned)atoi(argv[2]),chunk=(unsigned)atoi(argv[3]);CHECK(preset<3&&(gain==0||gain==100)&&chunk>=1&&chunk<=256);
    FILE *f=fopen(argv[4],"wbx");CHECK(f);CHECK(ht_init(42,preset));
    cmd(4,(int)gain,0,0);cmd(5,1,0,0);cmd(7,205,170,45);cmd(8,0,0,0);cmd(7,65,24,180);cmd(8,1,0,0);cmd(9,0,0,0);
    cmd(2,1,0,0);cmd(0,43,110,0);cmd(0,55,90,0);cmd(0,62,100,0);cmd(0,69,80,0);
    unsigned routed=0;
    for(unsigned block=0;block<80;block++){
        if(block==10)cmd(10,3,240,0);
        if(block==20){cmd(10,0,0,0);cmd(9,1,0,0);}
        if(block==32){cmd(1,43,0,0);cmd(1,55,0,0);cmd(1,62,0,0);cmd(1,69,0,0);cmd(2,0,0,0);cmd(0,48,115,0);cmd(0,60,90,0);cmd(0,67,80,0);}
        if(block==48){cmd(11,180,0,0);cmd(12,100,0,0);cmd(13,384,0,0);}
        if(block==60){cmd(1,48,0,0);cmd(1,60,0,0);cmd(1,67,0,0);}
        render(f,2400,chunk);CHECK(ht_info(1)==(int)((block+1)*2400));
        for(int j=0;j<4;j++)CHECK(ht_state(j)>=0&&ht_state(j)<=4096);
        int n=ht_state(10);CHECK(n>=0&&n<=128);routed+=(unsigned)n;
        printf("%u,%d,%d,%d,%d,%d\n",block,ht_state(0),ht_state(1),ht_state(2),ht_state(3),n);
    }
    CHECK(ht_finish());CHECK(ht_info(2)==1);CHECK(ht_event(ht_info(0)-1,0)==192000);CHECK(ht_event(ht_info(0)-1,1)==3);CHECK(!ht_command(0,60,127,0));
    int16_t *tail=ht_render(256);CHECK(tail);for(unsigned i=0;i<1280;i++)CHECK(tail[i]==0);CHECK(fwrite(tail,sizeof *tail,1280,f)==1280);CHECK(fclose(f)==0);fprintf(stderr,"preset=%u gain=%u routed=%u events=%d frames=192000 tail=256 PASS\n",preset,gain,routed,ht_info(0));return 0;
}
