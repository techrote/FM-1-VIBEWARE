#!/usr/bin/env python3
"""Prospective Ecophon-only RX completion stamp overlay for disposable Dinghy.
Based on VIBEWARE #186 prepare_legacy_rx_epoch.py (blob 669543f6...).
Apply only after the existing config/OTA overlays. No upstream writes.
"""
import hashlib
import sys
from pathlib import Path

PIN = '153411a00497517546b13f42e2aac3ccf5112c25'
OUTPUT = '44cea828d08377fc0c317a87e2a07bca04109bbe'
DECL = 'static volatile uint8_t sx_ready, sx_collect, sx_busy;'
PUBLISH = '            sx_frame_len = sx_pos;\n            RING_PUBLISH();'
GET = 'static int ota_frame_get(const uint8_t **p, uint32_t *n)\n{'
HELPER = ('static int eco_usb_rx_current(void) {\n'
          '    return *(volatile uint8_t *)&usb.config &&\n'
          '        cyd_rx_reset_epoch==*(volatile uint32_t *)&usb.resets &&\n'
          '        cyd_rx_config_epoch==cyd_config_epoch;\n}')

def blob_id(data):
    return hashlib.sha1(b'blob %d\0' % len(data) + data).hexdigest()

def overlay(source):
    replacements = (
        (DECL, DECL + '\n#ifdef CYD_ENDPOINT_SERVICE\nstatic volatile uint32_t cyd_rx_reset_epoch, cyd_rx_config_epoch;\n#endif'),
        (PUBLISH, '            sx_frame_len = sx_pos;\n'
                  '#ifdef CYD_ENDPOINT_SERVICE\n'
                  '            cyd_rx_reset_epoch = usb.resets;\n'
                  '            cyd_rx_config_epoch = cyd_config_epoch;\n'
                  '#endif\n'
                  '            RING_PUBLISH();'),
        (GET, '#ifdef CYD_ENDPOINT_SERVICE\n' + HELPER + '\n#endif\n' + GET),
    )
    for old, new in replacements:
        if source.count(old) != 1:
            raise ValueError('Ecophon RX epoch source anchor changed')
        source = source.replace(old, new)
    return source

if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit('usage: prepare_ecophon_rx_epoch.py DISPOSABLE_DINGHY_SOURCE')
    path = Path(sys.argv[1]) / 'firmware/src/usb.c'
    data = path.read_bytes()
    if blob_id(data) != PIN:
        raise SystemExit('refusing unexpected intermediate USB blob')
    result = overlay(data.decode('utf-8')).encode('utf-8')
    if blob_id(result) != OUTPUT:
        raise SystemExit('unexpected resulting USB blob')
    path.write_bytes(result)
    print('Ecophon RX completion epoch USB blob:', blob_id(result))
