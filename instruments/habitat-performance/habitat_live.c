/* Local singleton, serialized host audio owner. No wire or target ABI.
 * Notes/pedal/panic are immediate; ecological controls apply at 100ms boundaries.
 * Includes the pinned stereo panel; no allocation or I/O in render. */
#include "resource_route.h"
#include "environment_memory.h"
#include "stereo_panel.c"
#define HL_BLOCK 2400u
static Eco eco;
static EcoMemory mem;
static unsigned offset,ready,stopped,gain,responsive,bridge,patch,amount;
static unsigned ls,rs,left,right,moved,chosen,started;
static int16_t output[768],epcm[256];
static unsigned limit(unsigned a,unsigned b){return a<b?a:b;}
int hl_init(uint32_t seed,unsigned preset){
    if(preset>2)return 0;
    eco_reset(&eco,seed,preset);eco_memory_init(&mem);
    eco_memory_reset(&mem,(EcoEnvironment){eco.fertility,eco.sharing,eco.pressure});
    if(!panel_init(seed,4))return 0;
    static const int mat[4]={2,0,1,3},interval[4]={7,-5,12,0};
    for(int i=0;i<4;i++)if(!panel_command(4,i,mat[i],0,0)||!panel_command(5,i,interval[i],0,0)||!panel_command(8,i,96,0,88))return 0;
    offset=stopped=gain=responsive=patch=amount=ls=rs=left=right=moved=started=0;
    bridge=128;chosen=4;ready=1;return 1;
}
/* 0 note, 1 release, 2 pedal, 3 terminal panic, 4 gain, 5 responsive,
 * 6 bridge (128 auto), 7 environment F/S/P, 8 capture, 9 recall,
 * 10 resource route patch/amount. Unused operands must be zero. */
int hl_command(int op,int a,int b,int c){
    if(!ready||stopped)return 0;
    if(op<=3){if(!panel_command(op,-1,a,b,c))return 0;
        if(op==3){stopped=1;gain=amount=moved=0;chosen=4;eco_memory_stop(&mem);eco_mute(&eco,1);}return 1;}
    if(op==7)return a>=0&&b>=0&&c>=0&&eco_memory_manual(&mem,(unsigned)a,(unsigned)b,(unsigned)c);
    if(c)return 0;
    if(op==10){if(!range(a,0,3)||!range(b,0,ECO_CAP))return 0;patch=(unsigned)a;amount=(unsigned)b;return 1;}
    if(b)return 0;
    switch(op){case 4:if(!range(a,0,127))return 0;gain=(unsigned)a;return 1;
    case 5:if(!range(a,0,1))return 0;responsive=(unsigned)a;return 1;
    case 6:if(!range(a,0,128))return 0;bridge=(unsigned)a;return 1;
    case 8:return a>=0&&eco_memory_capture(&mem,(unsigned)a);
    case 9:return a>=0&&eco_memory_recall(&mem,(unsigned)a);default:return 0;}
}
/* Optional explicit boundary preparation before simultaneous note events.
 * Repeated calls at the same boundary do not advance the ecology twice. */
int hl_begin(void){
    if(!ready||offset)return 0;
    if(started)return 1;
    unsigned energy[4][2]={{0}},occ[4]={0},live=0,sum=0;
    for(unsigned p=0;p<4;p++)sum+=eco.resource[p];
    for(unsigned i=0;i<ECO_AGENTS;i++)if(eco.a[i].alive){EcoAgent *a=&eco.a[i];
        energy[a->patch][a->species]+=a->energy;occ[a->patch]++;live++;}
    if(!stopped){
        unsigned g=bridge==128?(responsive?limit(live*8u+eco.sharing/4u,127):64):bridge;
        if(!panel_command(7,-1,(int)g,1,0))return 0;
        for(int i=0;i<4;i++){
            unsigned a=64,b=56;int pos=32+i*64;
            if(responsive){unsigned w=255u-eco.pressure/2u;
                a=limit((energy[i][0]+energy[i][1]/4u)*w/(24u*255u),127);
                b=limit((energy[i][1]+energy[i][0]/4u)*w/(24u*255u),127);
                pos+=((int)eco.resource[i]-(int)(sum/4u))/64;
                if(pos<0)pos=0;
                if(pos>256)pos=256;
            }
            if(!panel_command(6,i,(int)a,(int)b,0)||!panel_command(10,i,pos,0,0))return 0;
        }
    }
    EcoEnvironment env=eco_memory_next(&mem);eco_controls(&eco,env.f,env.s,env.p,0);
    (void)eco_resource_route(&eco,patch,amount);
    moved=0;chosen=4;
    if(!stopped&&gain&&left!=right&&left+right>=16){
        unsigned diff=left>right?left-right:right-left;
        unsigned request=limit(diff*gain/127u,128);
        if(request){for(unsigned p=0;p<4;p++){
            int pos=panel_pan((int)p,1);
            if(pos<0||(left>right?pos<=128:pos>=128)||!occ[p])continue;
            if(chosen==4||eco.resource[p]<eco.resource[chosen])chosen=p;
        }if(chosen<4)moved=eco_resource_route(&eco,chosen,request);}
    }
    started=1;return 1;
}
/* interleaved resonator L,R and ecology mono; max 256 frames per call. */
int16_t *hl_render(unsigned n){
    if(!ready||!n||n>256)return 0;
    for(unsigned j=0;j<n;){
        if(!offset&&!hl_begin())return 0;
        unsigned k=limit(n-j,HL_BLOCK-offset);
        eco_render(&eco,epcm,k);int16_t *p=panel_stereo(k);if(!p)return 0;
        for(unsigned i=0;i<k;i++){
            int l=p[2*i],r=p[2*i+1];ls+=(unsigned)(l<0?-l:l);rs+=(unsigned)(r<0?-r:r);
            output[3*(j+i)]=(int16_t)l;output[3*(j+i)+1]=(int16_t)r;output[3*(j+i)+2]=epcm[i];
        }
        j+=k;offset+=k;if(offset==HL_BLOCK){offset=started=0;left=ls/HL_BLOCK;right=rs/HL_BLOCK;ls=rs=0;}
    }return output;
}
/* Actual local state; no device telemetry. */
int hl_state(int field){
    if(!ready)return -1;
    if(range(field,0,3))return eco.resource[field];
    if(range(field,4,7)){int n=0;for(unsigned i=0;i<ECO_AGENTS;i++)if(eco.a[i].alive&&eco.a[i].patch==field-4)n++;return n;}
    switch(field){case 8:return (int)left;case 9:return (int)right;case 10:return (int)moved;case 11:return (int)chosen;
    case 12:return (int)offset;case 13:return (int)stopped;case 14:return eco.fertility;case 15:return eco.sharing;case 16:return eco.pressure;
    default:return -1;}
}
