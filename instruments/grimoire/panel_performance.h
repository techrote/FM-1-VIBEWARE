#ifndef GRIMOIRE_PANEL_PERFORMANCE_H
#define GRIMOIRE_PANEL_PERFORMANCE_H
#include "sample_ribbon.h"
/* Serialized audio-owner semantic adapter, not a transport or ISR mailbox.
 * Gate ownership, command delivery and rate-cache invalidation stay external.
 * Finite gestures never start or stop notes; natural completion holds XY. */
typedef struct {
    GrSampleRibbon ribbon;
    uint32_t left;
} GrPanelPerformance;
static inline void grp_cancel(GrPanelPerformance *p) {
    grs_cancel(&p->ribbon);p->left=0;
}
static inline int grp_start(GrPanelPerformance *p,unsigned shape,unsigned speed,int dir,unsigned cycles) {
    static const uint8_t factory[3][8][2]={
        {{24,18},{48,48},{84,110},{108,76},{72,26},{36,98},{12,120},{36,46}},
        {{24,96},{44,104},{66,112},{88,120},{104,112},{88,104},{66,96},{44,104}},
        {{32,24},{48,30},{80,42},{96,48},{80,42},{48,30},{32,24},{24,30}}
    };
    if(shape>=3||cycles<1||cycles>4)return 0;
    if(!grs_arm(&p->ribbon,factory[shape],speed,dir))return 0;
    p->left=(256u/speed)*GR_SAMPLE_QUANTUM*cycles;return 1;
}
/* An unchanged knob sample is not a manual takeover. Use the actual other
 * axis, never a stale producer-side copy of the last commanded coordinates. */
static inline int grp_axis(GrPanelPerformance *p,Orbit *s,unsigned axis,unsigned value) {
    if(axis>1||value>127)return 0;
    if(value==(axis?s->y:s->x))return 1;
    return grs_take(&p->ribbon,s,axis?s->x:value,axis?value:s->y);
}
static inline void grp_resume(GrPanelPerformance *p,const Orbit *s) {grs_resume(&p->ribbon,s);}
/* A successful reset or panic requires the caller to flush the rate cache. */
static inline int grp_reset(GrPanelPerformance *p,Orbit *s,unsigned preset) {
    if(preset>=3)return 0;
    grp_cancel(p);orbit_reset(s,preset);return 1;
}
static inline void grp_panic(GrPanelPerformance *p,Orbit *s) {grp_cancel(p);orbit_panic(s);}
static inline void grp_render(GrPanelPerformance *p,Orbit *s,int16_t *out,size_t n) {
    if(p->left&&n){
        size_t chunk=n<p->left?n:p->left;
        grs_render(&p->ribbon,s,out,chunk);p->left-=(uint32_t)chunk;
        if(!p->left)grp_cancel(p);
        out+=chunk;n-=chunk;
    }
    if(n)orbit_render(s,out,n);
}
#endif
