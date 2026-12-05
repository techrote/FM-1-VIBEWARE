#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define SXQ 4u
static struct { uint8_t config; uint32_t resets; } usb;
static uint32_t cyd_config_epoch,so_r,so_w,sx_out_q[SXQ],sx_busy;
static unsigned ticks,mode,irq_depth,trigger;
static uint32_t ota_now_ms(void){return ticks;}
static void ota_idle(void);
static uint32_t irq_save(void){assert(!irq_depth);irq_depth=1;return 0;}
static void irq_restore(uint32_t lock){assert(!lock&&irq_depth);irq_depth=0;}
#define RING_PUBLISH() ((void)0)
#include "sender.h"
static void ota_idle(void){
    assert(!irq_depth);ticks+=501;
    if(trigger){trigger=0;if(mode==1)cyd_config_epoch++;else usb.resets++;so_r=so_w;
#if FIXED
        sx_open=0;
#endif
    }
}
static void init(void){usb.config=1;usb.resets=7;cyd_config_epoch=UINT32_MAX;so_r=so_w=UINT32_MAX-2;sx_open=sx_busy=ticks=trigger=0;}
int main(void){
    const uint8_t msg[]={0xf0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,0xf7};
    unsigned leaks=0;
    for(mode=1;mode<=2;mode++){
        init();trigger=1;int status=ota_wire_send(msg,sizeof msg);
        leaks+=(status!=-1||so_r!=so_w||sx_open||sx_busy);
        printf("%s status=%d pending=%u sx_open=%u busy=%u\n",mode==1?"config":"reset",status,so_w-so_r,(unsigned)sx_open,sx_busy);
    }
    init();assert(ota_wire_send(msg,sizeof msg)==-1&&sx_open&&!sx_busy&&so_w-so_r==SXQ);
    so_r=so_w;const uint8_t next[]={0xf0,5,0xf7};assert(ota_wire_send(next,sizeof next)==0&&!sx_open&&!sx_busy&&so_w-so_r==2);
    assert(sx_out_q[so_r%SXQ]==0xf705u&&sx_out_q[(so_r+1)%SXQ]==0xf705f007u);
    printf("generation leaks=%u/2; same-generation timeout/F7 recovery exact\n",leaks);
    assert(leaks==(FIXED?0u:2u));
    return leaks?1:0;
}
