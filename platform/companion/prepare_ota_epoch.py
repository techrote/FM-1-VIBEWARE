#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Sender derived from Dinghy usb.c, Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments.
"""Disposable Dinghy candidate only; apply after the witnessed config overlay.
Guard the exact intermediate USB blob and preserve non-CYD builds.
"""
import argparse
import hashlib
from pathlib import Path
PIN='1d598d0f035c9736bf276d95ce51beaa9d89660d'
PLATFORM_PIN='dbd8b685ab01dc92ef6571293851ec9c42795677'
FLASH_PIN='c5db7c2e6665d267623556177d2afbe939e8be99'
RECOVERY_PIN='8f7d068fc6f08a8e59b99978c23c7040bcab3822'
USB_INCLUDE='#include "usb.c"'
IRQ_PREFIX='''#ifdef CYD_ENDPOINT_SERVICE
/* The USB sender is defined before fm1_flash.h. Reuse its exact foreground
 * CLI/STI helpers; recovery polls USB synchronously and must not enable IRQs. */
static inline uint32_t irq_save(void);
static inline void irq_restore(uint32_t);
static uint8_t recovery_active;
static inline uint32_t cyd_ota_irq_save(void) {
    return recovery_active ? 0u : irq_save();
}
static inline void cyd_ota_irq_restore(uint32_t lock) {
    if (!recovery_active) irq_restore(lock);
}
#define irq_save cyd_ota_irq_save
#define irq_restore cyd_ota_irq_restore
#endif
'''
IRQ_SUFFIX='''
#ifdef CYD_ENDPOINT_SERVICE
#undef irq_save
#undef irq_restore
#endif
'''
def platform_overlay(s):
    if s.count(USB_INCLUDE) != 1 or s.count('static uint8_t recovery_active;') != 1:
        raise ValueError('unexpected platform IRQ anchors')
    return s.replace(USB_INCLUDE, IRQ_PREFIX + USB_INCLUDE + IRQ_SUFFIX)
DECL='static volatile uint32_t cyd_config_epoch;'
SEND_START='static int ota_wire_send(const uint8_t *p, uint32_t n)'
SEND_END='static int ota_frame_get(const uint8_t **p, uint32_t *n)'
LEGACY_OPEN='static uint8_t sx_open;'
CLEAR='        so_r = so_w;\n        sx_collect = 0;'
# irq exclusion bounds just one ring write. Never hold it while waiting.
NEW_SEND='''static int ota_wire_send(const uint8_t *p, uint32_t n)
{
    uint32_t i = 0, t0 = ota_now_ms(), lock = irq_save();
    uint32_t epoch = cyd_config_epoch, reset = usb.resets;
    if (!usb.config) { irq_restore(lock); return -1; }
    sx_busy = 1;
    irq_restore(lock);
    for (;;) {
        uint32_t k = 0, pkt;
        lock = irq_save();
        if (!usb.config || epoch != cyd_config_epoch || reset != usb.resets) {
            /* Configuration/reset owns old software TX retirement. */
            sx_open = 0; sx_busy = 0; irq_restore(lock); return -1;
        }
        if (!sx_open && i == n) { sx_busy = 0; irq_restore(lock); return 0; }
        if (so_w - so_r >= SXQ) {
            if (ota_now_ms() - t0 > 500u) {
                if (i > 0u) sx_open = 1;
                sx_busy = 0; irq_restore(lock); return -1;
            }
            irq_restore(lock); ota_idle(); continue;
        }
        if (sx_open) pkt = 5u | 0xF7u << 8;
        else {
            k = n - i >= 3u ? 3u : n - i;
            uint32_t cin = k == 3u && i + 3u < n ? 4u : k == 3u ? 7u : 4u + k;
            pkt = cin | (uint32_t)p[i] << 8 | (k > 1u ? (uint32_t)p[i + 1] << 16 : 0u) |
                  (k > 2u ? (uint32_t)p[i + 2] << 24 : 0u);
        }
        sx_out_q[so_w % SXQ] = pkt;
        RING_PUBLISH(); so_w++;
        if (sx_open) sx_open = 0; else i += k;
        irq_restore(lock);
    }
}
'''
def blob_id(b): return hashlib.sha1(b'blob %d\0'%len(b)+b).hexdigest()
def overlay(s):
    if s.count(DECL)!=1 or s.count(LEGACY_OPEN)!=1 or s.count(CLEAR)!=2 or s.count(SEND_START)!=1 or s.count(SEND_END)!=1:
        raise ValueError('unexpected source anchors')
    # Keep declaration earlier only for candidate, because reset/config can retire it.
    s=s.replace(DECL,DECL+'\n#if FELUCCA_OTA\nstatic uint8_t sx_open;\n#endif')
    # Replace only the later declaration, not the newly inserted one.
    start=s.index(SEND_START); pos=s.rindex(LEGACY_OPEN,0,start)
    s=s[:pos]+'#ifndef CYD_ENDPOINT_SERVICE\n'+s[pos:start]+'#endif\n'+s[start:]
    s=s.replace(CLEAR,CLEAR+'\n#ifdef CYD_ENDPOINT_SERVICE\n        sx_open = 0;\n#endif')
    start=s.index(SEND_START); end=s.index(SEND_END)
    return s[:start]+'#ifdef CYD_ENDPOINT_SERVICE\n'+NEW_SEND+'#else\n'+s[start:end]+'#endif\n'+s[end:]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('source',type=Path);a=p.parse_args();f=a.source/'firmware/src/usb.c';b=f.read_bytes()
    if blob_id(b)!=PIN: raise SystemExit('unexpected intermediate USB blob')
    platform=a.source/'firmware/src/platform.c'
    raw_platform=platform.read_bytes()
    for path, expected in ((platform, PLATFORM_PIN),
                           (a.source/'firmware/hal/fm1_flash.h', FLASH_PIN),
                           (a.source/'firmware/src/recovery.c', RECOVERY_PIN)):
        if blob_id(path.read_bytes()) != expected:
            raise SystemExit('unexpected IRQ integration source: '+str(path))
    out=overlay(b.decode()).encode()
    integrated=platform_overlay(raw_platform.decode()).encode()
    f.write_bytes(out);platform.write_bytes(integrated)
    print('OTA epoch corrected USB blob:',blob_id(out))
    print('OTA IRQ integration platform blob:',blob_id(integrated))
if __name__=='__main__': main()
