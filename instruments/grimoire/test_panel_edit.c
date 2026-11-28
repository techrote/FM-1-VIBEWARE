#include "panel_edit.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t trace=2166136261u;
static unsigned cases,blocks,changed,unchanged,invalid;
static void mix(unsigned v){trace=(trace^(uint16_t)v)*16777619u;}
static void compare(GrPanelPerformance *a,Orbit *x,GrPanelPerformance *b,Orbit *y,size_t n) {
    int16_t u[997],v[997];
    while(n){size_t k=n>997?997:n;grp_render(a,x,u,k);
        for(size_t i=0;i<k;i++)grp_render(b,y,v+i,1);
        assert(!memcmp(u,v,k*sizeof(*u)));assert(!memcmp(x,y,sizeof(*x)));
        assert(!memcmp(a,b,sizeof(*a)));for(size_t i=0;i<k;i++)mix((unsigned)u[i]);
        n-=k;blocks++;}
}
static int oracle(GrPanelPerformance *p,Orbit *s,unsigned x,unsigned y) {
    if(x>127||y>127)return -1;
    if(x==s->x&&y==s->y)return 0;
    assert(grs_take(&p->ribbon,s,x,y));return 1;
}
static unsigned expected(unsigned v,int32_t d){int64_t n=(int64_t)v+d;return n<0?0:n>127?127:(unsigned)n;}
int main(void) {
    static const int32_t deltas[]={INT32_MIN,-128,-1,0,1,128,INT32_MAX};
    static const unsigned offsets[]={1,479,480,481,959,1441};
    for(unsigned preset=0;preset<3;preset++)for(unsigned shape=0;shape<3;shape++)
    for(unsigned t=0;t<sizeof(offsets)/sizeof(*offsets);t++)for(unsigned axis=0;axis<3;axis++)
    for(unsigned d=0;d<sizeof(deltas)/sizeof(*deltas);d++){
        GrPanelPerformance a={0},b={0};Orbit x,y;orbit_reset(&x,preset);y=x;
        orbit_gate(&x,1);orbit_gate(&y,1);assert(grp_start(&a,shape,4,1,1));b=a;
        compare(&a,&x,&b,&y,offsets[t]);
        unsigned oldx=x.x,oldy=x.y;uint32_t left=a.left;uint8_t phase=a.ribbon.phase;
        int r=grp_edit_delta(&a,&x,axis,deltas[d]);
        int e=axis>1?-1:oracle(&b,&y,axis?oldx:expected(oldx,deltas[d]),axis?expected(oldy,deltas[d]):oldy);
        assert(r==e);assert(a.left==left&&a.ribbon.phase==phase&&x.gate==1);
        if(r==1){changed++;assert(a.ribbon.manual);}else if(!r){unchanged++;assert(!a.ribbon.manual);}else{invalid++;assert(!a.ribbon.manual);}
        assert(grp_edit_xy(&a,&x,128,0)==-1);assert(grp_edit_xy(&a,&x,x.x,x.y)==0);
        compare(&a,&x,&b,&y,1001);r=grp_edit_xy(&a,&x,11,123);e=oracle(&b,&y,11,123);assert(r==e);
        compare(&a,&x,&b,&y,481);grp_resume(&a,&x);grp_resume(&b,&y);
        compare(&a,&x,&b,&y,4321);grp_panic(&a,&x);grp_panic(&b,&y);
        compare(&a,&x,&b,&y,997);assert(!x.gate&&!x.energy&&!x.env&&!a.left);cases++;
    }
    /* Explicitly catch stale producer Y: initial Y=70, first factory point Y=18. */
    GrPanelPerformance a={0};Orbit x;int16_t v;orbit_reset(&x,0);orbit_gate(&x,1);
    assert(grp_start(&a,0,4,1,1));grp_render(&a,&x,&v,1);assert(x.y==18);
    assert(grp_edit_delta(&a,&x,1,10)==1&&x.y==28&&x.x==24);
    printf("PASS %u cases, %u exact PCM/state blocks, changed %u unchanged %u invalid %u, trace %08x\n",cases,blocks,changed,unchanged,invalid,trace);
    return 0;
}
