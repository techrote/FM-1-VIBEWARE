#!/usr/bin/env python3
"""Stamp completed legacy CY1 RX with its actual transport lifetime.
Apply only to the disposable legacy Xeno/Grimoire USB candidate after the
existing config/OTA overlays. No upstream, Ecophon or wire changes.
"""
import hashlib
import sys
from pathlib import Path

PIN = '153411a00497517546b13f42e2aac3ccf5112c25'
DECL = "static volatile uint8_t sx_ready, sx_collect, sx_busy;"
PUBLISH = "            sx_frame_len = sx_pos;\n            RING_PUBLISH();"
GET = "static int ota_frame_get(const uint8_t **p, uint32_t *n)\n{"
HELPER = "static int legacy_rx_current(void) {\n    return usb.config && cyd_rx_reset_epoch==usb.resets &&\n        cyd_rx_config_epoch==cyd_config_epoch;\n}"

def blob_id(data):
    return hashlib.sha1(b'blob %d\0' % len(data) + data).hexdigest()

def overlay(source):
    replacements = (
        (DECL, DECL + '\nstatic volatile uint32_t cyd_rx_reset_epoch, cyd_rx_config_epoch;'),
        (PUBLISH, '            sx_frame_len = sx_pos;\n'
                  '            cyd_rx_reset_epoch = usb.resets;\n'
                  '            cyd_rx_config_epoch = cyd_config_epoch;\n'
                  '            RING_PUBLISH();'),
        (GET, HELPER + '\n' + GET),
    )
    for old, new in replacements:
        if source.count(old) != 1:
            raise ValueError('legacy RX epoch source anchor changed')
        source = source.replace(old, new)
    return source

if __name__ == '__main__':
    path = Path(sys.argv[1]) / 'firmware/src/usb.c'
    data = path.read_bytes()
    if blob_id(data) != PIN:
        raise SystemExit('refusing unexpected intermediate USB blob')
    result = overlay(data.decode('utf-8')).encode('utf-8')
    path.write_bytes(result)
    print('Legacy RX completion epoch USB blob:', blob_id(result))
