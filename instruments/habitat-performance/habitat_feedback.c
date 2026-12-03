/* Offline closed-loop Habitat Choir successor. No target or wire ABI. */
/* Offline two-core composition; no target, transport or shared runtime ABI.
 * Build with exact habitat_score.c and stereo_panel.c dependencies. */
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
static int feedback_render(const Score *s,FILE *out,unsigned strength,int transpose,unsigned chunk){
    Eco e;EcoMemory m;unsigned at=0,patch=0,amount=0,stopped=0,left=0,right=0;
    static const int chords[5][4]={{48,55,63,74},{44,55,60,72},{51,58,67,77},{43,55,62,72},{48,55,63,74}};
    static const int material[4]={2,0,1,3},interval[4]={7,-5,12,0};
    eco_reset(&e,s->seed,s->preset);eco_memory_init(&m);eco_memory_reset(&m,(EcoEnvironment){e.fertility,e.sharing,e.pressure});
    if(!panel_init(s->seed,4))return 0;
    for(int i=0;i<4;i++)if(!panel_command(4,i,material[i],0,0)||!panel_command(5,i,interval[i],0,0)||!panel_command(8,i,96,0,88))return 0;
    puts("block,slot,occupancy,energy0,energy1,contact0,contact1,pan,responsive");
    fputs("block,prior_left,prior_right,chosen,moved,resource0,resource1,resource2,resource3\n",stderr);
    for(unsigned block=0;block<=s->blocks;block++){
        while(at<s->count&&s->e[at].block==block){const Event *v=&s->e[at++];
            switch(v->op){case 0:if(!eco_memory_manual(&m,v->a,v->b,v->c))return 0;break;
            case 1:if(!eco_memory_capture(&m,v->a))return 0;break;
            case 2:if(!eco_memory_recall(&m,v->a))return 0;break;
            case 3:patch=v->a;amount=v->b;break;
            case 4:stopped=1;break;}}
        if(block==s->blocks)stopped=1;
        if(stopped){eco_memory_stop(&m);eco_mute(&e,1);amount=0;if(!panel_command(3,-1,0,0,0))return 0;}
        else{
            if(!prepare(&e,block>=32,block))return 0;
            if(block>=4&&block<154){unsigned phase=(block-4)%30,phrase=(block-4)/30;
                if(phase<4&&!panel_command(0,-1,chords[phrase][phase]+transpose,96+(int)phase*5,0))return 0;
                if(phase>=24&&phase<28&&!panel_command(1,-1,chords[phrase][phase-24]+transpose,0,0))return 0;
            }
        }
        EcoEnvironment env=eco_memory_next(&m);eco_controls(&e,env.f,env.s,env.p,0);
        unsigned before=total(&e),moved=eco_resource_route(&e,patch,amount),chosen=4;
        if(total(&e)!=before||moved>amount)return 0;
        unsigned flow=(!stopped&&block>=32)?feedback_route(&e,left,right,strength,&chosen):0;
        if(total(&e)!=before||flow>128)return 0;
        if(fprintf(stderr,"%u,%u,%u,%u,%u,%u,%u,%u,%u\n",block,left,right,chosen,flow,e.resource[0],e.resource[1],e.resource[2],e.resource[3])<0)return 0;
        int16_t epcm[FRAMES];eco_render(&e,epcm,FRAMES);
        unsigned ls=0,rs=0;
        for(unsigned j=0;j<FRAMES;){unsigned n=cap(FRAMES-j,chunk);int16_t *p=panel_stereo(n);if(!p)return 0;
            for(unsigned k=0;k<n;k++){
                int l=p[2*k],r=p[2*k+1];ls+=(unsigned)(l<0?-l:l);rs+=(unsigned)(r<0?-r:r);
                if(stopped&&(l||r||epcm[j+k]))return 0;
                if(!le(out,(uint16_t)l,2)||!le(out,(uint16_t)r,2)||!le(out,(uint16_t)epcm[j+k],2))return 0;
            }j+=n;
        }
        left=ls/FRAMES;right=rs/FRAMES;
    }
    return at==s->count&&fflush(stdout)==0&&fflush(stderr)==0;
}
int main(int argc,char **argv){
    unsigned strength,offset,chunk;
    if(argc!=6||!numbers(argv[3],&strength,1)||strength>127||!numbers(argv[4],&offset,1)||offset<5||offset>19||!numbers(argv[5],&chunk,1)||!chunk||chunk>256)return 2;
    FILE *in=fopen(argv[1],"rb");if(!in)return 2;
    Score score;int ok=load(in,&score);if(fclose(in)!=0)ok=0;
    if(!ok||score.blocks!=164)return 2;
    FILE *out=fopen(argv[2],"wbx");if(!out)return 2;
    ok=feedback_render(&score,out,strength,(int)offset-12,chunk);if(fclose(out)!=0)ok=0;
    if(!ok){remove(argv[2]);return 1;}return 0;
}
