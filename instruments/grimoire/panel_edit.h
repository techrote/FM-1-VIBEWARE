#ifndef GRIMOIRE_PANEL_EDIT_H
#define GRIMOIRE_PANEL_EDIT_H
#include "panel_performance.h"
/* Apply detached commands at the serialized audio owner. These results refer
 * to actual applied XY, not mailbox admission or a transport acknowledgement. */
enum { GR_EDIT_INVALID=-1, GR_EDIT_UNCHANGED=0, GR_EDIT_CHANGED=1 };
static inline int grp_edit_xy(GrPanelPerformance *p,Orbit *s,unsigned x,unsigned y) {
    if(x>127u||y>127u)return GR_EDIT_INVALID;
    if(x==s->x&&y==s->y)return GR_EDIT_UNCHANGED;
    (void)grs_take(&p->ribbon,s,x,y);
    return GR_EDIT_CHANGED;
}
static inline int grp_edit_delta(GrPanelPerformance *p,Orbit *s,unsigned axis,int32_t delta) {
    if(axis>1u)return GR_EDIT_INVALID;
    /* Clamp before addition, including INT32_MIN/MAX from a faulty producer. */
    if(delta>127)delta=127;
    if(delta< -127)delta= -127;
    int32_t v=(int32_t)(axis?s->y:s->x)+delta;
    unsigned next=v<0?0u:v>127?127u:(unsigned)v;
    return grp_edit_xy(p,s,axis?s->x:next,axis?next:s->y);
}
#endif
