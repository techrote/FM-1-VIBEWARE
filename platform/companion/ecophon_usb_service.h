#ifndef VW_ECOPHON_USB_SERVICE_H
#define VW_ECOPHON_USB_SERVICE_H
/* Private emulator candidate only. Include after the pinned Dinghy platform.
 * Foreground owns framing and USB; only callback work holds panel IRQ exclusion.
 * No live telemetry, remote panic or default legacy registry change. */
#include "ecophon_cyd_candidate.h"
enum { ECO_USB_INSTRUMENT=8, ECO_USB_CAPS=1024 };
typedef struct {
    EcoCydCandidate candidate;
    CydEndpoint endpoint;
    uint8_t reply[CYD_ENDPOINT_MAX_FRAME];
    size_t reply_size;
    uint32_t deferrals,reset_epoch,config_epoch;
} EcoUsbService;
/* Pinned Dinghy increments this counter in the USB reset ISR. */
static uint32_t eco_usb_epoch(void) { return *(volatile uint32_t *)&usb.resets; }
static uint32_t eco_usb_config_epoch(void) { return cyd_config_epoch; }
static int eco_usb_current(const EcoUsbService *s) {
    return *(volatile uint8_t *)&usb.config && s->reset_epoch==eco_usb_epoch()&&s->config_epoch==eco_usb_config_epoch();
}
static int eco_usb_open(void *ctx,uint32_t peer) {
    EcoUsbService *s=ctx;
    uint32_t lock=irq_save();
    int ok=eco_usb_current(s)&&eco_cyd_open(&s->candidate,peer);
    irq_restore(lock);return ok;
}
static void eco_usb_close(void *ctx,uint32_t peer) {
    uint32_t lock=irq_save();
    eco_cyd_close(&((EcoUsbService *)ctx)->candidate,peer);
    irq_restore(lock);
}
static int eco_usb_dispatch(void *ctx,uint8_t op,const uint8_t *p,size_t n,
                            uint8_t *reply_op,uint8_t *out,size_t *out_n) {
    uint32_t lock=irq_save();
    EcoUsbService *s=ctx;
    int result=eco_usb_current(s)?eco_cyd_dispatch(&s->candidate,op,p,n,reply_op,out,out_n):3;
    irq_restore(lock);return result;
}
/* Once per app lifetime; do not reset boot-lifetime history on disconnect. */
static void eco_usb_init(EcoUsbService *s,EcoPanelQueue *panel) {
    s->candidate.panel=panel;
    s->reset_epoch=eco_usb_epoch();
    s->config_epoch=eco_usb_config_epoch();
    s->endpoint=(CydEndpoint){.instrument=ECO_USB_INSTRUMENT,.source=2,
        .typed_caps=ECO_USB_CAPS,.context=s,.open=eco_usb_open,
        .close=eco_usb_close,.typed=eco_usb_dispatch};
}
/* Existing Dinghy USB-MIDI ring: enqueue the complete short SysEx or defer.
 * Never partially enqueue a response, busy-wait, or call USB in app_audio. */
static int eco_usb_try_reply_epoch(const uint8_t *data,size_t length,uint32_t epoch,uint32_t config_epoch) {
    uint32_t packets=(uint32_t)((length+2u)/3u),at=0;
    /* USB timer ISR consumes this ring and discards it on bus reset.
     * Do not let reset interleave the admission check and publication. */
    uint32_t lock=irq_save();
    if(!usb.config||eco_usb_epoch()!=epoch||eco_usb_config_epoch()!=config_epoch||sx_open||so_w-so_r+packets>SXQ){irq_restore(lock);return 0;}
    uint32_t write=so_w;
    sx_busy=1;
    while(at<length) {
        uint32_t k=(uint32_t)length-at;if(k>3u)k=3u;
        uint32_t cin=k==3u&&at+3u<length?4u:k==3u?7u:4u+k;
        sx_out_q[write%SXQ]=cin|((uint32_t)data[at]<<8)|
            (k>1u?(uint32_t)data[at+1]<<16:0u)|(k>2u?(uint32_t)data[at+2]<<24:0u);
        write++;at+=k;
    }
    RING_PUBLISH();so_w=write;
    sx_busy=0;irq_restore(lock);return 1;
}
/* Keep the original helper for the ring-only regression. */
static inline int eco_usb_try_reply(const uint8_t *data,size_t length) {
    return eco_usb_try_reply_epoch(data,length,eco_usb_epoch(),eco_usb_config_epoch());
}
/* The pinned ISR clears the TX ring on reset but leaves a completed RX frame
 * ready. A foreground stall can miss config=0 entirely. Retire only a CY1
 * frame completed in an old transport lifetime. A current first discovery
 * must survive synchronization: the companion never implicitly resends it.
 * Do not consume unrelated OTA messages. */
static int eco_usb_sync(EcoUsbService *s) {
    uint32_t epoch=eco_usb_epoch(),config_epoch=eco_usb_config_epoch();
    if(s->reset_epoch!=epoch||s->config_epoch!=config_epoch) {
        const uint8_t *body;uint32_t length;
        cyd_endpoint_disconnect(&s->endpoint);s->reply_size=0;
        if(ota_frame_get(&body,&length)&&length>=3u&&body[0]==0x7d&&body[1]=='C'&&body[2]=='Y'
           &&!eco_usb_rx_current())ota_frame_done();
        s->reset_epoch=epoch;s->config_epoch=config_epoch;
    }
    if(!eco_usb_current(s)){cyd_endpoint_disconnect(&s->endpoint);s->reply_size=0;return 0;}
    return 1;
}
static void eco_usb_service(EcoUsbService *s,uint32_t now) {
    const uint8_t *body;uint32_t length,session=s->endpoint.session;
    if(!eco_usb_sync(s))return;
    cyd_endpoint_tick(&s->endpoint,now);
    if(session&&!s->endpoint.session)s->reply_size=0;
    if(s->reply_size) {
        if(!eco_usb_try_reply_epoch(s->reply,s->reply_size,s->reset_epoch,s->config_epoch)){s->deferrals++;return;}
        s->reply_size=0;
    }
    if(ota_frame_get(&body,&length)&&length>=3u&&body[0]==0x7d&&body[1]=='C'&&body[2]=='Y') {
        /* A new completion may arrive after the entry synchronization.
         * Preserve it until the endpoint has retired the older lifetime. */
        if(!eco_usb_current(s)) {(void)eco_usb_sync(s);return;}
        if(!eco_usb_rx_current()) {ota_frame_done();(void)eco_usb_sync(s);return;}
        if(length<=CYD_ENDPOINT_MAX_FRAME-2u) {
            uint8_t message[CYD_ENDPOINT_MAX_FRAME];message[0]=0xf0;
            for(uint32_t i=0;i<length;i++)message[i+1]=body[i];
            message[length+1]=0xf7;
            (void)cyd_endpoint_receive(&s->endpoint,message,length+2u,now,s->reply,&s->reply_size);
        } else s->endpoint.rejected++;
        ota_frame_done();
    }
    if(s->reply_size&&eco_usb_try_reply_epoch(s->reply,s->reply_size,s->reset_epoch,s->config_epoch))s->reply_size=0;
    else if(s->reply_size)s->deferrals++;
    (void)eco_usb_sync(s);
}
#endif
