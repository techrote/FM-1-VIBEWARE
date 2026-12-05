#!/usr/bin/env python3
"""Focused native sender and Ecophon recovery regression; no USB hardware claim.
Run before modifying the exact disposable Dinghy USB source.
"""
import argparse
from pathlib import Path
import subprocess
import tempfile
import prepare_config_epoch as config
import prepare_ota_epoch as ota

ROOT = Path(__file__).resolve().parents[2]
TEST = ROOT / 'platform/emulator/tests/eco_cyd_usb'
HERE = ROOT / 'platform/companion'
PLATFORM = ROOT / 'platform/emulator'
ENGINE = ROOT / 'instruments/ecophon'
EXPECTED = '153411a00497517546b13f42e2aac3ccf5112c25'
FLAGS = ['-std=c11', '-Wall', '-Wextra', '-Werror', '-pedantic', '-O2',
         '-fsanitize=undefined', '-fno-sanitize-recover=all']


def selected_case(source):
    anchor = '    case 0x0009:'
    assert source.count(anchor) == 1
    start = source.index(anchor)
    end = source.index('        goto ack;', start) + len('        goto ack;')
    return source[start:end] + '\n'


def execute(cc, args, executable, expected):
    subprocess.run([cc, *FLAGS, *map(str, args), '-o', str(executable)], check=True)
    result = subprocess.run([str(executable)], check=False)
    if result.returncode != expected:
        raise SystemExit(f'{cc}: expected exit {expected}, got {result.returncode}')


def qualify(raw, intermediate, corrected):
    assert corrected.count(ota.NEW_SEND) == 1
    old = raw[raw.index(ota.SEND_START):raw.index(ota.SEND_END)]
    mock = (TEST / 'platform.c').read_text()
    anchor = 'static struct { uint8_t config; uint32_t resets; } usb;'
    assert mock.count(anchor) == 1
    mock = mock.replace(anchor, 'static struct { uint8_t config,sx_on,rx_pend; uint32_t resets; } usb;')
    anchor = 'static uint32_t sx_open,sx_busy,so_w,so_r,sx_out_q[SXQ];'
    assert mock.count(anchor) == 1
    mock = mock.replace(anchor, anchor+'\nstatic uint32_t mo_r,mo_w,sx_collect;')
    with tempfile.TemporaryDirectory(prefix='ecophon ota epoch ') as directory:
        work = Path(directory)
        (work / 'platform.c').write_text(mock)
        for cc in ('gcc', 'clang'):
            for fixed, body, source in ((0, old, intermediate), (1, ota.NEW_SEND, corrected)):
                print(f'{cc}: FIXED={fixed}', flush=True)
                (work / 'sender.h').write_text('static uint8_t sx_open;\n' + body)
                execute(cc, ['-Wno-unused-function', f'-DFIXED={fixed}', '-I'+directory,
                             TEST / 'test_ota_epoch_sender.c'], work / 'sender', 1-fixed)
                (work / 'generated-config-case.h').write_text(selected_case(source))
                execute(cc, ['-I'+directory, '-I'+str(PLATFORM), '-I'+str(HERE), '-I'+str(ENGINE),
                             TEST / 'test_ota_epoch_recovery.c', HERE / 'cyd_endpoint.c',
                             ENGINE / 'ecophon.c'], work / 'recovery', 1-fixed)


def qualify_irq_binding():
    # Exercise the actual injected source in its target include order. The
    # native mock checks lock balance and that polling recovery never enables IRQs.
    sample = '#include <stdint.h>\n#include <assert.h>\n#include "usb.c"\nstatic uint8_t recovery_active;\n'
    sender = '''static void send_one(void) {
    uint32_t lock=irq_save(); irq_restore(lock);
}
'''
    tail = '''
#ifdef irq_save
#error IRQ alias escaped USB include
#endif
#ifdef irq_restore
#error IRQ alias escaped USB include
#endif
static unsigned depth, entries;
static inline uint32_t irq_save(void) { assert(!depth); ++depth; ++entries; return 0u; }
static inline void irq_restore(uint32_t v) { assert(!v && depth==1); --depth; }
int main(void) {
    send_one(); assert(!depth && entries==1);
    recovery_active=1; send_one(); assert(!depth && entries==1);
    recovery_active=0; send_one(); assert(!depth && entries==2);
    return 0;
}
'''
    source = ota.platform_overlay(sample).replace(ota.USB_INCLUDE, sender)+tail
    with tempfile.TemporaryDirectory(prefix='ecophon irq binding ') as directory:
        work = Path(directory)
        (work/'binding.c').write_text(source)
        for cc in ('gcc', 'clang'):
            execute(cc, ['-DCYD_ENDPOINT_SERVICE=1', work/'binding.c'], work/'binding', 0)
            print(f'{cc}: PASS early IRQ binding, foreground balance and polling recovery', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    args = parser.parse_args()
    raw = (args.source / 'firmware/src/usb.c').read_bytes()
    if config.blob_id(raw) != config.PIN:
        raise SystemExit('unrecognized original Dinghy usb.c')
    original = raw.decode('utf-8')
    intermediate = config.overlay(original)
    if ota.blob_id(intermediate.encode()) != ota.PIN:
        raise SystemExit('unrecognized intermediate USB blob')
    corrected = ota.overlay(intermediate)
    if ota.blob_id(corrected.encode()) != EXPECTED:
        raise SystemExit('unexpected final USB blob')
    qualify_irq_binding()
    qualify(original, intermediate, corrected)


if __name__ == '__main__':
    main()
