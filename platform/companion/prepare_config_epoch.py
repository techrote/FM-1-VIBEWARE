#!/usr/bin/env python3
"""Candidate-only overlay for a disposable exact Dinghy source checkout.
No upstream writes. Does not patch hardware or claim actual USB execution.
"""
import argparse
import hashlib
from pathlib import Path

PIN = '42b0f36761d96b684cb17a925ed514d306f68e73'
DECL = 'static struct {\n    uint8_t up, config, pend_addr, has_pend_addr, e0_tx, e0_zlp;'
ASSIGN = '        usb.config = s[2];\n        if (usb.config == 1u)'
DECL_ADD = '''#ifdef CYD_ENDPOINT_SERVICE
/* Separate from bus-reset diagnostics. Every accepted configuration starts
 * a new endpoint lifetime, including repeated configuration 1. */
static volatile uint32_t cyd_config_epoch;
#endif
'''
HOOK = '''#ifdef CYD_ENDPOINT_SERVICE
        ++cyd_config_epoch;
        /* Retire outgoing transport work as on bus reset. A completed RX
         * frame remains foreground-owned; the service discards only CY1. */
        mo_r = mo_w;
        usb.sx_on = 0;
        usb.rx_pend = 0;
#if FELUCCA_OTA
        so_r = so_w;
        sx_collect = 0;
#endif
#endif
'''

def blob_id(data):
    return hashlib.sha1(b'blob %d\0' % len(data) + data).hexdigest()

def overlay(source):
    if source.count(DECL) != 1 or source.count(ASSIGN) != 1:
        raise ValueError('pinned configuration anchors changed')
    return source.replace(DECL, DECL_ADD + DECL).replace(ASSIGN, HOOK + ASSIGN)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path, help='ephemeral source root')
    args = parser.parse_args()
    path = args.source / 'firmware/src/usb.c'
    data = path.read_bytes()
    if blob_id(data) != PIN:
        raise SystemExit('refusing non-pinned or already modified usb.c')
    output = overlay(data.decode('utf-8')).encode('utf-8')
    path.write_bytes(output)
    print('Dinghy usb.c original blob:', PIN)
    print('Dinghy usb.c candidate blob:', blob_id(output))

if __name__ == '__main__':
    main()
