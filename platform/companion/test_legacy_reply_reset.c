/* Extracted identical production try_reply function, with Dinghy I/O modeled.
 * Pinned usb.c reset: usb.resets++, usb.config=0, so_r=so_w.
 * No real CPU scheduling or USB execution is claimed. */
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#define SXQ 64u
static struct { uint8_t config; uint32_t resets; } usb;
#if EPOCH_SERVICE
static volatile uint32_t cyd_config_epoch;
#endif
static volatile uint32_t so_w,so_r;
static uint32_t sx_out_q[SXQ];
static volatile uint8_t sx_busy,sx_open;
static unsigned locked, pending, calls, trigger, before_lock;
static void reset_isr(void) {
    assert(!locked);usb.resets++;usb.config=0;so_r=so_w;
}
static void publish_hook(void) {
    if(++calls==trigger) {
        if(locked)pending=1;else reset_isr();
    }
}
#define RING_PUBLISH() publish_hook()
#if FIXED
static uint32_t irq_save(void) {
    assert(!locked);
    if(before_lock) {before_lock=0;reset_isr();usb.config=1;}
    locked=1;return 0;
}
static void irq_restore(uint32_t lock) {
    assert(!lock&&locked);locked=0;
    if(pending){pending=0;reset_isr();}
}
#endif
#include "reply.inc"
static void init(uint32_t start,unsigned used) {
    usb.config=1;usb.resets=UINT32_MAX;so_r=start;so_w=start+used;
#if EPOCH_SERVICE
    legacy_reset_epoch=usb.resets;legacy_config_epoch=cyd_config_epoch=UINT32_MAX;
#endif
    memset(sx_out_q,0,sizeof sx_out_q);
    sx_busy=sx_open=0;locked=pending=calls=trigger=before_lock=0;
}
static void expected(const uint8_t *msg,size_t n,uint32_t start) {
    unsigned count=0;
    for(size_t at=0;at<n;) {
        unsigned k=(unsigned)(n-at);if(k>3u)k=3u;
        unsigned cin=k==3u&&at+3u<n?4u:k==3u?7u:4u+k;
        uint32_t word=cin;
        for(unsigned i=0;i<k;i++)word|=(uint32_t)msg[at+i]<<(8u*(i+1u));
        assert(sx_out_q[(start+count)%SXQ]==word);at+=k;count++;
    }
    assert(so_w==start+count);
}
int main(void) {
    unsigned normal=0, refused=0, leaks=0, reset_cases=0;
    uint8_t msg[63];msg[0]=0xf0;
    const uint32_t starts[]={0,UINT32_MAX-2u};
    for(unsigned z=0;z<2;z++)for(unsigned n=15;n<=63;n++) {
        for(unsigned i=1;i<n-1;i++)msg[i]=(uint8_t)(i%128u);
        msg[n-1]=0xf7;
        unsigned packets=(n+2u)/3u;
        /* Exact fit and one-short admission, across counter rollover. */
        init(starts[z],SXQ-packets);
        uint32_t w=so_w,r=so_r;
        assert(try_reply(msg,n));expected(msg,n,w);assert(so_r==r&&!sx_busy&&!locked);normal++;
        init(starts[z],SXQ-packets+1u);w=so_w;r=so_r;
        assert(!try_reply(msg,n)&&so_w==w&&so_r==r&&!calls&&!sx_busy&&!locked);refused++;
        init(starts[z],0);sx_open=1;assert(!try_reply(msg,n)&&so_w==so_r&&!calls);refused++;
        init(starts[z],0);usb.config=0;assert(!try_reply(msg,n)&&so_w==so_r&&!calls);refused++;
        /* Original publishes once per packet; correction publishes once per
         * message. Inject reset at actual publication hook(s). */
#if FIXED
        unsigned hooks=1;
#else
        unsigned hooks=packets;
#endif
        for(unsigned k=1;k<=hooks;k++) {
            init(starts[z],0);trigger=k;
            assert(try_reply(msg,n));assert(usb.resets==0&&!usb.config&&!sx_busy&&!locked&&!pending);
            unsigned stale=so_w-so_r;
            if(stale)leaks++;
#if FIXED
            assert(stale==0);
#else
            assert(stale==packets-k+1u);
#endif
            reset_cases++;
        }
#if FIXED
        /* Reset/reconfiguration after epoch sample but before IRQ admission. */
        init(starts[z],0);before_lock=1;
        assert(!try_reply(msg,n)&&usb.resets==0&&usb.config&&so_w==so_r&&!calls&&!locked);refused++;
#endif
    }
    printf("%s: normal=%u refusal=%u injected_reset=%u stale_packet_cases=%u\n",FIXED?"candidate":"original",normal,refused,reset_cases,leaks);
    return leaks?1:0;
}
