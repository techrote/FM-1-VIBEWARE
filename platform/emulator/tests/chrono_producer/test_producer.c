#include <stdio.h>
#include <setjmp.h>
#include "chrono_app.c"
static jmp_buf done;
static unsigned step,comparisons,sounding;
static uint32_t trace=2166136261u;
static CmRuntime reference;
static const struct {uint32_t buttons,notes;int32_t k1,k2,k3;} script[]={
 {1u<<BTN_PLAY,0,3,-2,1},
 {1u<<BTN_EDIT,(1u<<25)|(1u<<1),1,1,0},
 {0,0,-2,0,0},
 {0,0,0,-1,2},
 {1u<<BTN_EDIT,0,4,3,0},
 {1u<<BTN_EDIT,1u<<26,0,0,0},
 {1u<<BTN_HOME,0,INT32_MAX,INT32_MIN,100},
 {1u<<BTN_PLAY,0,0,0,0},
 {0,0,1,0,0}
};
static unsigned oracle(unsigned mask,unsigned n,int32_t rot,int32_t dens){
 unsigned hits=0;for(unsigned i=0;i<n;i++)hits+=(mask>>i)&1u;
 int64_t h=(int64_t)hits+dens;unsigned want=h<0?0:h>(int64_t)n?n:(unsigned)h;
 if(want!=hits){mask=0;for(unsigned i=0;i<want;i++)mask|=1u<<(i*n/want);}
 unsigned out=0;for(unsigned i=0;i<n;i++)if(mask&(1u<<i)){int64_t j=((int64_t)i+rot)%n;if(j<0)j+=n;out|=1u<<(unsigned)j;}return out;
}
static void pattern(unsigned lane,unsigned toggle,int32_t rot,int32_t dens){unsigned n=reference.core.lane[lane].length,mask=reference.core.lane[lane].mask;mask^=toggle&((1u<<n)-1);assert(cm_score_pattern_edit(&reference.score,&reference.core,lane,n,oracle(mask,n,rot,dens))!=CM_KNOB_REJECT);}
static void check(unsigned n){
 assert(!locked);for(unsigned i=0;i<3;i++)assert(encoder_reads[i]==n+1&&encoder_mock[i]==0);
 switch(n){
 case 0: assert(cm_runtime_reset(&reference,0,42)&CM_PERF_FLUSH);assert(cm_controls(&reference.core,reference.core.bpm+3,reference.core.warp-2,reference.core.variation+1));assert(cm_runtime_transport(&reference,CM_ORIGIN_PANEL,CM_TRANSPORT_START));break;
 case 1: pattern(1,1u<<1,1,1);break;
 case 2: pattern(1,0,-2,0);break;
 case 3: assert(cm_controls(&reference.core,reference.core.bpm,reference.core.warp,reference.core.variation+2));pattern(1,0,0,-1);break;
 case 4: assert(cm_controls(&reference.core,reference.core.bpm+4,reference.core.warp+3,reference.core.variation));break;
 case 5: break;
 case 6: assert(cm_runtime_transport(&reference,CM_ORIGIN_COMPANION,CM_TRANSPORT_PANIC));break;
 case 7: assert(cm_runtime_transport(&reference,CM_ORIGIN_PANEL,CM_TRANSPORT_START));break;
 case 8: pattern(2,0,1,0);break;
 default: assert(0);
 }
 for(unsigned k=0;k<64;k++){
  int32_t a[514]={0},b[514]={0};app_audio(a,257);cm_runtime_audio(&reference,b,257);
  assert(!memcmp(a,b,sizeof a));assert(!memcmp(&runtime.core,&reference.core,sizeof runtime.core));assert(runtime.owner==reference.owner);assert(runtime.rate.phase==reference.rate.phase&&runtime.rate.valid==reference.rate.valid&&runtime.rate.sample==reference.rate.sample);
  for(unsigned i=0;i<257;i++){assert(a[2*i]==a[2*i+1]);if(n==6)assert(a[2*i]==0);sounding+=a[2*i]!=0;trace=(trace^(uint16_t)a[2*i])*16777619u;comparisons++;}
 }
}
static void platform_poll(void){
 if(step)check(step-1);
 if(step==sizeof script/sizeof script[0])longjmp(done,1);
 buttons_mock=script[step].buttons;fm1_in.notes=script[step].notes;
 encoder_mock[0]=script[step].k1;encoder_mock[1]=script[step].k2;encoder_mock[2]=script[step].k3;step++;
}
int main(void){if(!setjmp(done))app_main();assert(lcd_mapping_seen);assert(sounding);printf("PASS %u producer polls, %u exact stereo frames, %u sounding, trace %08x, LCD mapping and HOME/restart\n",step,comparisons,sounding,trace);return 0;}
