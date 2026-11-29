#include <stdio.h>
#include <setjmp.h>
#include "xeno_app.c"
#define B(x) (1u<<BTN_##x)
#define K(n) (1u<<((n)-1))
#define MAX 50000u
static int32_t actual[2*MAX],expected[2*MAX];
static jmp_buf done;
static unsigned step,comparisons,sounding;
static XenoPanelRuntime ref;
static XenoPanelQueue rq;
static const struct {uint32_t buttons,keys,edges;int32_t d,e,c;XenoPanelEvent want;unsigned n,valid,editor;} script[]={
 {B(EDIT),K(1),0,-12,17,0,{.flags=XP_CAPTURE,.slot=0,.damping=-12,.excitation=17},0,1,1},
 {0,K(1),0,0,0,0,{0},0,1,1}, /* held key doesn't repeat */
 {0,0,K(4),0,0,0,{.flags=XP_RECALL,.slot=1},1000,1,1}, /* empty recall */
 {0,K(1)|K(2),0,0,0,0,{0},0,1,1}, /* ambiguous */
 {0,K(9),0,0,0,0,{0},0,1,1}, /* out of editor range */
 {B(SEQ),K(2),0,0,0,0,{.flags=XP_SEQ},11000,1,1}, /* transport wins */
 {0,0,0,0,0,0,{0},0,1,1},
 {0,K(2),0,0,0,0,{.flags=XP_CAPTURE,.slot=1},0,3,1}, /* mid-journey */
 {0,0,0,0,0,0,{0},MAX,3,1},
 {B(SEL),0,K(3),0,0,0,{.flags=XP_PRESET},0,3,1}, /* reset, not recall */
 {0,K(3),0,0,0,0,{.flags=XP_RECALL,.slot=0},MAX,3,1},
 {B(EDIT)|B(PLAY),K(6),0,0,0,0,{.flags=XP_KEY|XP_PLAY,.note=53},10000,3,0},
 {B(EDIT),0,K(4),0,0,0,{.flags=XP_RECALL,.slot=1},0,3,1},
 {B(EDIT),K(8),0,0,0,0,{.flags=XP_KEY,.note=55},MAX,3,0},
 {B(EDIT),0,K(3),0,0,0,{.flags=XP_RECALL,.slot=0},10000,3,1},
 {0,0,0,1,0,0,{.damping=1},0,3,1},
 {0,0,K(3),0,0,0,{.flags=XP_RECALL,.slot=0},0,3,1},
 {B(HOME)|B(EDIT)|B(PLAY),K(1),0,INT32_MAX,INT32_MIN,0,{.flags=XP_HOME},MAX,3,0},
 {0,K(1),0,0,0,0,{0},0,3,0},
 {B(PLAY),0,K(6),0,0,0,{.flags=XP_PLAY|XP_KEY,.note=53},MAX,3,0}
};
static void check(unsigned i){
 const XenoPanelEvent *w=&script[i].want;unsigned n=script[i].n;
 assert(!locked);for(unsigned k=0;k<3;k++)assert(encoder_reads[k]==i+1&&encoder_mock[k]==0);
 if(w->flags&XP_HOME){assert(panel.panic&&panel.count==0);}
 else if(w->flags||w->damping||w->excitation||w->coupling){
   assert(!panel.panic&&panel.count==1);XenoPanelEvent a=panel.event[0];
   assert(a.flags==w->flags&&a.note==w->note&&a.slot==w->slot&&a.damping==w->damping&&a.excitation==w->excitation&&a.coupling==w->coupling);
 } else assert(!panel.count&&!panel.panic);
 if(w->flags||w->damping||w->excitation||w->coupling)assert(xeno_panel_submit(&rq,w));
 memset(actual,0,sizeof actual);memset(expected,0,sizeof expected);app_audio(actual,n);
 if(!n)xeno_panel_boundary(&rq,&ref,expected,0);
 for(unsigned off=0;off<n;){unsigned k=n-off<127?n-off:127;xeno_panel_boundary(&rq,&ref,expected+2*off,k);off+=k;}
 assert(!memcmp(actual,expected,sizeof actual));
 assert(runtime.note==ref.note&&runtime.playing==ref.playing&&runtime.preset==ref.preset);
 XenoTargetView a=xeno_target_view(&runtime.target),b=xeno_target_view(&ref.target);
 assert(!memcmp(&a.applied,&b.applied,sizeof a.applied)&&a.memory_valid==b.memory_valid&&a.active==b.active&&a.elapsed==b.elapsed);
 assert(!memcmp(a.mode,b.mode,sizeof a.mode));assert(a.memory_valid==script[i].valid);
 assert(!memcmp(&runtime.target.perf.bank,&ref.target.perf.bank,sizeof ref.target.perf.bank));
 assert((strstr(lcd210,"EDIT EXIT")!=NULL)==script[i].editor);
 unsigned nz=0;for(unsigned j=0;j<n;j++){assert(actual[2*j]==actual[2*j+1]);nz+=actual[2*j]!=0;}
 if(i==11||i==13||i==19)assert(nz>100);
 if(i==17)assert(nz==0&&!a.active&&!runtime.playing);
 comparisons+=n;sounding+=nz;
 if(i==10||i==13){unsigned slot=i==10?0:1;assert(!memcmp(&a.applied,&runtime.target.perf.bank.slot[slot],sizeof a.applied));}
 if(i==15)assert(!a.active);
 if(i==2)assert(!a.active);
 if(i==8)assert(!strcmp(lcd158,"BOTH SLOTS SET"));
}
static void platform_poll(void){
 if(step)check(step-1);
 if(step==sizeof script/sizeof script[0])longjmp(done,1);
 unsigned i=step++;buttons_mock=script[i].buttons;fm1_in.notes=script[i].keys;edge_mock=script[i].edges;
 encoder_mock[0]=script[i].d;encoder_mock[1]=script[i].e;encoder_mock[2]=script[i].c;
}
int main(void){if(!setjmp(done))app_main();printf("Xeno memory producer PASS: %u polls, %u exact stereo frames, %u sounding, slot/panel/IRQ/display/HOME\n",step,comparisons,sounding);}
