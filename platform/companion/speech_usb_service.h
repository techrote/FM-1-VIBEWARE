/* SPDX-License-Identifier: MIT */
#ifndef VW_SPEECH_USB_SERVICE_H
#define VW_SPEECH_USB_SERVICE_H
/* Included after the app's endpoint, queued reply and lifecycle callbacks.
 * The pinned IRQ helpers are NOT nestable: speech planning alone may
 * temporarily release this foreground lock, then reacquire and validate it.
 * Main owns endpoint and serialization; USB IRQ owns generation counters.
 */
static uint32_t legacy_reset_epoch, legacy_config_epoch;
static int legacy_current(void) {
    return *(volatile uint8_t *)&usb.config &&
        legacy_reset_epoch==*(volatile uint32_t *)&usb.resets &&
        legacy_config_epoch==cyd_config_epoch;
}
/* Caller holds IRQ exclusion: disconnect the old endpoint, but retain a
 * completed CY1 frame received in the new configured transport lifetime.
 * Its wire session is still validated by the now-disconnected endpoint.
 * Preserve foreign OTA ownership and never dispatch a retired RX frame. */
static int legacy_sync(void) {
    uint32_t reset=*(volatile uint32_t *)&usb.resets, config=cyd_config_epoch;
    if(reset!=legacy_reset_epoch || config!=legacy_config_epoch || !usb.config) {
        const uint8_t *body;uint32_t length;
        cyd_endpoint_disconnect(&endpoint);queued_size=0;
        if(ota_frame_get(&body,&length)&&length>=3u&&body[0]==0x7d&&body[1]=='C'&&body[2]=='Y'
           &&!legacy_rx_current()) ota_frame_done();
        legacy_reset_epoch=reset;legacy_config_epoch=config;
    }
    return legacy_current();
}
/* Reply bytes belong to the generation in which they were created, NOT the
 * generation sampled at retry. Check and publish under one IRQ exclusion. */
static int try_reply(const uint8_t *data,size_t length) {
    uint32_t packets=(uint32_t)((length+2u)/3u),at=0;
    uint32_t lock=irq_save();
    if(!legacy_current()||sx_open||so_w-so_r+packets>SXQ){
        irq_restore(lock);return 0;
    }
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
static void companion_service(void) {
    const uint8_t *body;uint32_t length;
    uint32_t lock=irq_save();
    if(!legacy_sync()){irq_restore(lock);return;}
    uint32_t session=endpoint.session;
    cyd_endpoint_tick(&endpoint,fm1_ms);
    if(session&&!endpoint.session)queued_size=0;
    irq_restore(lock);
    if(queued_size) {
        if(!try_reply(queued_reply,queued_size)){target_reply_deferrals++;return;}
        queued_size=0;
    }
    /* Copy and release the completed RX before dispatch. Speech planners may
     * temporarily enable IRQs; their callbacks revalidate the epoch before
     * publishing commands. Retire any old reply/session after dispatch and
     * preserve a newly completed current-lifetime RX for the next poll. */
    lock=irq_save();
    if(!legacy_sync()){irq_restore(lock);return;}
    if(ota_frame_get(&body,&length)&&length>=3u&&body[0]==0x7d&&body[1]=='C'&&body[2]=='Y') {
        if(length<=CYD_ENDPOINT_MAX_FRAME-2u) {
            uint8_t message[CYD_ENDPOINT_MAX_FRAME];
            message[0]=0xf0;
            for(uint32_t i=0;i<length;i++)message[i+1]=body[i];
            message[length+1]=0xf7;
            ota_frame_done();
            (void)cyd_endpoint_receive(&endpoint,message,length+2u,fm1_ms,queued_reply,&queued_size);
        } else { endpoint.rejected++; ota_frame_done(); }
        if(!legacy_sync()){irq_restore(lock);return;}
    }
    if(!queued_size)queued_size=cyd_endpoint_reply(&endpoint,queued_reply);
    irq_restore(lock);
    if(queued_size&&try_reply(queued_reply,queued_size))queued_size=0;
    else if(queued_size)target_reply_deferrals++;
}
#endif
