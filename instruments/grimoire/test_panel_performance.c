#include "panel_performance.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static const uint8_t paths[3][8][2]={
    {{24,18},{48,48},{84,110},{108,76},{72,26},{36,98},{12,120},{36,46}},
    {{24,96},{44,104},{66,112},{88,120},{104,112},{88,104},{66,96},{44,104}},
    {{32,24},{48,30},{80,42},{96,48},{80,42},{48,30},{32,24},{24,30}}
};
static int16_t a[7919],b[7919];
static uint32_t trace=2166136261u;
static unsigned compare(unsigned preset,unsigned shape,unsigned speed,int dir,unsigned cycles,unsigned part) {
    Orbit x,y;orbit_reset(&x,preset);orbit_reset(&y,preset);
    GrPanelPerformance p={0};assert(grp_start(&p,shape,speed,dir,cycles));
    GrPanelPerformance saved=p;assert(!grp_start(&p,3,speed,dir,cycles));assert(!grp_start(&p,shape,0,dir,cycles));assert(!grp_start(&p,shape,speed,0,cycles));assert(!grp_start(&p,shape,speed,dir,5));assert(!memcmp(&saved,&p,sizeof(p)));
    orbit_gate(&x,1);orbit_gate(&y,1);
    unsigned end=480u*(256u/speed)*cycles,phase=0,manual=0,blend=0,fx=0,fy=0,pos=0,blocks=0;
    const unsigned boundary[]={701,1001,2701,7701,end-3,end+7,end+1001,end+4001};
    for(unsigned e=0;e<8;e++){
        while(pos<boundary[e]){
            unsigned n=part?1u+(pos*13u+7u)%7919u:7919u;
            if(n>boundary[e]-pos)n=boundary[e]-pos;
            for(unsigned i=0;i<n;i++){
                unsigned t=pos+i;
                if(t<end&&t%480u==0){
                    unsigned j=phase/32u,k=phase%32u,next=(j+1u)%8u;
                    if(!manual){
                        unsigned xx=(paths[shape][j][0]*(32u-k)+paths[shape][next][0]*k+16u)/32u;
                        unsigned yy=(paths[shape][j][1]*(32u-k)+paths[shape][next][1]*k+16u)/32u;
                        if(blend){xx=(fx*(blend-1u)+xx*(9u-blend)+4u)/8u;yy=(fy*(blend-1u)+yy*(9u-blend)+4u)/8u;blend--;}
                        orbit_xy(&x,xx,yy);
                    }
                    phase=(phase+(dir>0?speed:256u-speed))%256u;
                }
                orbit_render(&x,a+i,1);
            }
            grp_render(&p,&y,b,n);assert(!memcmp(a,b,n*sizeof(*a)));assert(!memcmp(&x,&y,sizeof(x)));
            for(unsigned i=0;i<n;i++){trace^=(uint16_t)b[i];trace*=16777619u;if(e==7)assert(!b[i]);}
            pos+=n;blocks++;
        }
        if(e==0){saved=p;assert(grp_axis(&p,&y,1,y.y));assert(!grp_axis(&p,&y,2,1));assert(!grp_axis(&p,&y,0,128));assert(!memcmp(&saved,&p,sizeof(p)));}
        if(e==1){unsigned v=(x.x+1u)%128u;manual=1;orbit_xy(&x,v,x.y);assert(grp_axis(&p,&y,0,v));}
        if(e==2){manual=0;blend=8;fx=x.x;fy=x.y;grp_resume(&p,&y);}
        if(e==3){orbit_gate(&x,0);orbit_gate(&y,0);}
        if(e==4){orbit_gate(&x,1);orbit_gate(&y,1);}
        if(e==5){assert(!p.left&&!p.ribbon.speed&&y.gate);}
        if(e==6){grp_panic(&p,&y);orbit_panic(&x);assert(!p.left&&!p.ribbon.speed&&!y.gate);}
    }
    assert(grp_start(&p,shape,speed,dir,cycles));orbit_gate(&y,1);grp_render(&p,&y,b,11);assert(grp_reset(&p,&y,preset));assert(!p.left&&!p.ribbon.speed&&!y.gate);grp_render(&p,&y,b,64);for(unsigned i=0;i<64;i++)assert(!b[i]);
    return blocks;
}
int main(void){
    unsigned cases=0,blocks=0;
    for(unsigned p=0;p<3;p++)for(unsigned s=0;s<3;s++)for(unsigned v=1;v<=4;v*=2)for(int d=-1;d<=1;d+=2)for(unsigned c=1;c<=4;c+=3)for(unsigned k=0;k<2;k++){blocks+=compare(p,s,v,d,c,k);cases++;}
    printf("PASS %u cases, %u exact PCM/state blocks, trace %08x, adapter %zu bytes\n",cases,blocks,(unsigned)trace,sizeof(GrPanelPerformance));
    return 0;
}
