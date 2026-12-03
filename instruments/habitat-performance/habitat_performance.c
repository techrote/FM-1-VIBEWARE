/* Editable two-core host composition. Local score semantics, not a wire ABI. */
#define main habitat_original_main
#include "habitat_score.c"
#undef main
#include "stereo_panel.c"

static unsigned cap(unsigned x,unsigned limit){return x<limit?x:limit;}
static int prepare(const Eco *e,unsigned responsive,unsigned block){
    unsigned energy[4][2]={{0}},occupancy[4]={0},live=0;
    for(unsigned i=0;i<ECO_AGENTS;i++)if(e->a[i].alive){
        const EcoAgent *a=&e->a[i];
        if(a->patch>=4||a->species>1||a->energy>ECO_CAP)return 0;
        energy[a->patch][a->species]+=a->energy;occupancy[a->patch]++;live++;
    }
    unsigned sum=total(e);
    if(!panel_command(7,-1,responsive?(int)cap(live*8u+e->sharing/4u,127):64,1,0))return 0;
    for(int i=0;i<4;i++){
        unsigned a=64,b=56;int pos=32+i*64;
        if(responsive){
            unsigned weight=255u-e->pressure/2u;
            a=cap((energy[i][0]+energy[i][1]/4u)*weight/(24u*255u),127);
            b=cap((energy[i][1]+energy[i][0]/4u)*weight/(24u*255u),127);
            pos+=(int)((int)e->resource[i]-(int)(sum/4u))/64;
            if(pos<0)pos=0;
            if(pos>256)pos=256;
        }
        if(!panel_command(6,i,(int)a,(int)b,0)||!panel_command(10,i,pos,0,0))return 0;
        if(printf("%u,%d,%u,%u,%u,%u,%u,%d,%u\n",block,i,occupancy[i],energy[i][0],energy[i][1],a,b,pos,responsive)<0)return 0;
    }
    return 1;
}
static unsigned feedback_route(Eco *e,unsigned left,unsigned right,unsigned strength,unsigned *chosen){
    *chosen=4;
    if(!strength||left==right||left+right<16)return 0;
    unsigned diff=left>right?left-right:right-left;
    unsigned request=cap(diff*strength/127u,128);
    if(!request)return 0;
    for(unsigned p=0;p<4;p++){
        int pos=panel_pan((int)p,1);
        if(pos<0||(left>right?pos<=128:pos>=128))continue;
        unsigned occupied=0;
        for(unsigned i=0;i<ECO_AGENTS;i++)if(e->a[i].alive&&e->a[i].patch==p)occupied=1;
        if(occupied&&(*chosen==4||e->resource[p]<e->resource[*chosen]))*chosen=p;
    }
    return *chosen==4?0:eco_resource_route(e,*chosen,request);
}
#define MUSIC_MAX 512u
/* block op a b c. 0 note on; 1 off; 2 pedal; 3 feedback gain;
 * 4 ecological preparation enable; 5 bridge override (128 = ecological/default).
 * Initial gain zero, ecological mapping disabled, bridge automatic. */
typedef struct { unsigned count; Event e[MUSIC_MAX]; } Music;
static int music_load(FILE *f,Music *m,const Score *s){
    char buf[128];unsigned v[5],stop=s->blocks;int r;
    for(unsigned i=0;i<s->count;i++)if(s->e[i].op==4)stop=s->e[i].block;
    m->count=0;
    while((r=line(f,buf,sizeof buf))==1){
        if(m->count==MUSIC_MAX||!numbers(buf,v,5)||v[0]>=stop||v[1]>5||v[4])return 0;
        if(m->count&&v[0]<m->e[m->count-1].block)return 0;
        if(v[1]<=1){if(v[2]<36||v[2]>84||v[3]>127||(v[1]==1&&v[3]))return 0;}
        else if(v[3]||v[2]>(v[1]==3?127u:v[1]==5?128u:1u))return 0;
        m->e[m->count++]=(Event){v[0],v[1],v[2],v[3],v[4]};
    }
    return r==0;
}
static int performance(const Score *s,const Music *music,FILE *out,unsigned chunk){
    Eco e;EcoMemory m;unsigned at=0,mt=0,patch=0,amount=0,stopped=0,left=0,right=0;
    unsigned strength=0,responsive=0,bridge=128;
    static const int material[4]={2,0,1,3},interval[4]={7,-5,12,0};
    eco_reset(&e,s->seed,s->preset);eco_memory_init(&m);eco_memory_reset(&m,(EcoEnvironment){e.fertility,e.sharing,e.pressure});
    if(!panel_init(s->seed,4))return 0;
    for(int i=0;i<4;i++)if(!panel_command(4,i,material[i],0,0)||!panel_command(5,i,interval[i],0,0)||!panel_command(8,i,96,0,88))return 0;
    puts("block,slot,occupancy,energy0,energy1,contact0,contact1,pan,responsive");
    fputs("block,prior_left,prior_right,chosen,moved,resource0,resource1,resource2,resource3,gain,responsive,bridge\n",stderr);
    for(unsigned block=0;block<=s->blocks;block++){
        while(at<s->count&&s->e[at].block==block){const Event *v=&s->e[at++];
            switch(v->op){case 0:if(!eco_memory_manual(&m,v->a,v->b,v->c))return 0;break;
            case 1:if(!eco_memory_capture(&m,v->a))return 0;break;
            case 2:if(!eco_memory_recall(&m,v->a))return 0;break;
            case 3:patch=v->a;amount=v->b;break;
            case 4:stopped=1;break;}}
        if(block==s->blocks)stopped=1;
        unsigned end=mt;
        while(end<music->count&&music->e[end].block==block){const Event *v=&music->e[end++];
            if(v->op==3)strength=v->a;else if(v->op==4)responsive=v->a;else if(v->op==5)bridge=v->a;}
        if(stopped){eco_memory_stop(&m);eco_mute(&e,1);amount=0;strength=0;if(!panel_command(3,-1,0,0,0))return 0;}
        else{
            if(!prepare(&e,responsive,block))return 0;
            if(bridge!=128&&!panel_command(7,-1,(int)bridge,1,0))return 0;
            for(;mt<end;mt++){const Event *v=&music->e[mt];if(v->op<=2&&!panel_command((int)v->op,-1,(int)v->a,(int)v->b,0))return 0;}
        }
        EcoEnvironment env=eco_memory_next(&m);eco_controls(&e,env.f,env.s,env.p,0);
        unsigned before=total(&e),moved=eco_resource_route(&e,patch,amount),chosen=4;
        if(total(&e)!=before||moved>amount)return 0;
        unsigned flow=stopped?0:feedback_route(&e,left,right,strength,&chosen);
        if(total(&e)!=before||flow>128)return 0;
        if(fprintf(stderr,"%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",block,left,right,chosen,flow,e.resource[0],e.resource[1],e.resource[2],e.resource[3],strength,responsive,bridge)<0)return 0;
        int16_t epcm[FRAMES];eco_render(&e,epcm,FRAMES);unsigned ls=0,rs=0;
        for(unsigned j=0;j<FRAMES;){unsigned n=cap(FRAMES-j,chunk);int16_t *p=panel_stereo(n);if(!p)return 0;
            for(unsigned k=0;k<n;k++){
                int l=p[2*k],r=p[2*k+1];ls+=(unsigned)(l<0?-l:l);rs+=(unsigned)(r<0?-r:r);
                if(stopped&&(l||r||epcm[j+k]))return 0;
                if(!le(out,(uint16_t)l,2)||!le(out,(uint16_t)r,2)||!le(out,(uint16_t)epcm[j+k],2))return 0;
            }j+=n;
        }
        left=ls/FRAMES;right=rs/FRAMES;
    }
    return at==s->count&&mt==music->count&&fflush(stdout)==0&&fflush(stderr)==0;
}
int main(int argc,char **argv){
    unsigned chunk;Score score;Music music;
    if(argc!=5||!numbers(argv[4],&chunk,1)||!chunk||chunk>256)return 2;
    FILE *in=fopen(argv[1],"rb");if(!in)return 2;
    int ok=load(in,&score);if(fclose(in)!=0)ok=0;if(!ok)return 2;
    in=fopen(argv[2],"rb");if(!in)return 2;
    ok=music_load(in,&music,&score);if(fclose(in)!=0)ok=0;if(!ok)return 2;
    FILE *out=fopen(argv[3],"wbx");if(!out)return 2;
    ok=performance(&score,&music,out,chunk);if(fclose(out)!=0)ok=0;
    if(!ok){remove(argv[3]);return 1;}return 0;
}
