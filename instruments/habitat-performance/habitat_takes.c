/* Host-only bounded performance journal over frozen Habitat Orchestra.
 * Timestamp is the number of rendered 24 kHz frames, not UI wall time.
 * A take has at most 4096 admitted events and 120 seconds. Reserve one
 * event for terminal panic; no allocation, I/O or wire protocol. */
#include "habitat_orchestra.c"
#define HT_EVENTS 4096u
#define HT_FRAMES 2880000u
static int32_t journal[HT_EVENTS][5];
static unsigned entries,frame,sealed,take_ready;
static int16_t take_pcm[1280];
int ht_init(uint32_t seed,unsigned preset){
    if(!ho_init(seed,preset))return 0;
    entries=frame=sealed=0;take_ready=1;return 1;
}
static void ht_append(int op,int a,int b,int c){
    int32_t *v=journal[entries++];v[0]=(int32_t)frame;v[1]=op;v[2]=a;v[3]=b;v[4]=c;
}
int ht_finish(void){
    if(!take_ready)return 0;
    if(sealed)return 1;
    if(!ho_command(3,0,0,0))return 0;
    ht_append(3,0,0,0);sealed=1;return 1;
}
int ht_command(int op,int a,int b,int c){
    if(!take_ready||sealed)return 0;
    if(op==3)return !a&&!b&&!c&&ht_finish();
    if(entries==HT_EVENTS-1){(void)ht_finish();return 0;}
    if(!ho_command(op,a,b,c))return 0;
    ht_append(op,a,b,c);return 1;
}
int16_t *ht_render(unsigned n){
    if(!take_ready||!n||n>256)return 0;
    unsigned k=sealed?0:limit(n,HT_FRAMES-frame);
    if(k){int16_t *p=ho_render(k);if(!p)return 0;
        for(unsigned i=0;i<5*k;i++)take_pcm[i]=p[i];
        frame+=k;
        if(frame==HT_FRAMES&&!ht_finish())return 0;
    }
    for(unsigned i=5*k;i<5*n;i++)take_pcm[i]=0;
    return take_pcm;
}
int ht_event(int i,int field){
    if(!take_ready||i<0||(unsigned)i>=entries||!range(field,0,4))return -1;
    return journal[i][field];
}
int ht_info(int field){
    if(!take_ready)return -1;
    switch(field){case 0:return (int)entries;case 1:return (int)frame;
    case 2:return (int)sealed;default:return -1;}
}
int ht_state(int field){return take_ready?ho_state(field):-1;}
