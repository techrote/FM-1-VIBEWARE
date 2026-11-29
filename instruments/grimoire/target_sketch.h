#ifndef GRIMOIRE_TARGET_SKETCH_H
#define GRIMOIRE_TARGET_SKETCH_H
#include "target_performance.h"
/* Instrument-local authored path operations. Call only at the serialized audio
 * owner; the caller owns gate, rate cache, transport and admission. */
static inline int grt_sketch_start(GrTargetPerformance *t,
        const uint8_t points[8][2],unsigned speed,int direction,unsigned cycles) {
    if(cycles<1u||cycles>4u||!grs_arm(&t->performance.ribbon,points,speed,direction))
        return GR_EDIT_INVALID;
    t->performance.left=(256u/speed)*GR_SAMPLE_QUANTUM*cycles;
    t->performance.ribbon.manual=1;
    grp_resume(&t->performance,&t->orbit);
    return GR_EDIT_CHANGED;
}
/* An applied path replacement preserves phase, fractional quantum, finite
 * duration and direction. Manual ownership remains manual; otherwise blend
 * from the applied XY over the existing eight-tick transition. */
static inline int grt_sketch_replace(GrTargetPerformance *t,const uint8_t points[8][2]) {
    GrSampleRibbon *r=&t->performance.ribbon;
    if(!points||!r->speed||!t->performance.left)return GR_EDIT_INVALID;
    unsigned changed=0;
    for(unsigned i=0;i<8;i++)for(unsigned j=0;j<2;j++) {
        if(points[i][j]>127u)return GR_EDIT_INVALID;
        if(points[i][j]!=r->path[i][j])changed=1;
    }
    if(!changed)return GR_EDIT_UNCHANGED;
    for(unsigned i=0;i<8;i++)for(unsigned j=0;j<2;j++)r->path[i][j]=points[i][j];
    if(!r->manual){r->manual=1;grp_resume(&t->performance,&t->orbit);}
    return GR_EDIT_CHANGED;
}
#endif
