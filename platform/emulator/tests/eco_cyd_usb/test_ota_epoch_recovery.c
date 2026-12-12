/* Actual Ecophon service and engine, selected configuration handler;
 * hardware/IRQ behavior modeled, not emulator evidence. */
#define VIBEWARE_ECOPHON_CYD_CANDIDATE 1
#include "ecophon_app.c"
#include <stdio.h>
#include <string.h>
#define FELUCCA_OTA 1
#define FELUCCA_UAC 1
#define S_INTRRX1E 1u
#define UAC_RATE 44100u
static void ep1_config(void){}
static void sie_wr(unsigned r,unsigned v){assert(r==S_INTRRX1E&&!v);}
static void uac_stream(unsigned v){assert(!v);}
static void uac_rate_set(unsigned v){assert(v==UAC_RATE);}
static int configure(unsigned value){
    uint8_t s[8]={0,9,(uint8_t)value,0,0,0,0,0};
    switch(0x0009u){
#include "generated-config-case.h"
    default:goto stall;
    }
ack:return 1;
stall:return 0;
}
static void platform_poll(void){}
static const uint8_t discover[]={0xf0,0x7d,'C','Y',1,0,1,91,0,0,0,0,0,1,8,0xf7};
static int32_t pcm[8820],ref[8820];
int main(void){
    (void)app_main;
    usb.config=1;eco_usb_init(&companion,&panel);
    assert(eco_panel_submit(&panel,&(EcoPanelEvent){.flags=EP_PLAY}));app_audio(pcm,0);
    EcoPanelRuntime expected=runtime;EcoPanelQueue local={0};
    /* An interrupted previous OTA sender leaves sx_open set. */
    sx_open=1;assert(configure(1));
    eco_usb_service(&companion,10);
    mock_body=discover+1;mock_length=sizeof discover-2;
    mock_rx_reset_epoch=usb.resets;mock_rx_config_epoch=cyd_config_epoch;
    eco_usb_service(&companion,20);
    unsigned blocked=companion.reply_size!=0||so_w==so_r;
    assert(companion.endpoint.session==91);
    app_audio(pcm,4410);eco_panel_boundary(&local,&expected,ref,4410);
    assert(!memcmp(pcm,ref,sizeof pcm));
    printf("fresh discovery reply blocked=%u, sx_open=%u, standalone PCM exact\n",blocked,sx_open);
    return blocked?1:0;
}
