#!/usr/bin/env python3
"""Serialized native regression using actual target excerpts and Voxform core.
Run: python platform/emulator/test_voxform_local_fifo.py CHECKOUT --cc gcc
Use --expect-defect only for the exact predecessor negative control.
Not an IRQ, USB, emulator or physical test.
"""
import argparse
import pathlib
import struct
import subprocess
import tempfile

DRIVER = r'''
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include "voxform.h"
#include "rate.h"
#define RING_PUBLISH() ((void)0)
static uint32_t fm1_ticks(void){return 0;}
typedef struct {
    uint8_t values[8], preset, note, gate, meters[6], output_peak;
    uint16_t revision;
} CydState;
#include "adapter-0.inc"
#include "adapter-1.inc"
#include "adapter-2.inc"
static void key_input(uint32_t down){
#include "adapter-keymap.inc"
#include "adapter-3.inc"
}
static void midi_input(uint8_t md1){
    unsigned type=0x90u;uint8_t md2=100;
    for(unsigned i=0;i<1;i++){
#include "adapter-4.inc"
    }
}
#define N 1024u
static void render(int32_t *out){memset(out,0,2u*N*sizeof *out);app_audio(out,N);}
int main(int argc,char **argv){
    if(argc!=4)return 2;
    int midi=atoi(argv[1]),extra=atoi(argv[2]);
    if(midi){for(unsigned n=37;n<=40;n++)midi_input((uint8_t)n);}else key_input(15u);
    assert(event_write==4u&&event_read==0u);
    if(extra){if(midi)midi_input(84u);else key_input(1u<<26);}
    assert(event_write==4u&&event_read==0u&&event_overflow==(unsigned)extra);
    unsigned pitch=desired.midi,version=desired.version;
    FILE *f=fopen(argv[3],"wb");assert(f);
    int32_t pcm[2u*N];
    for(unsigned i=0;i<4;i++){
        render(pcm);assert(applied_version==version&&observations[observation_slot].note==pitch);
        assert(fwrite(pcm,sizeof pcm,1,f)==1u);
    }
    assert(!fclose(f));assert(event_read==event_write);
    if(midi)midi_input(84u);else key_input(1u<<26);
    assert(event_write-event_read==1u);render(pcm);assert(event_read==event_write);
    assert(desired.midi==(midi?84:74));
    panic_now();render(pcm);for(unsigned i=0;i<2u*N;i++)assert(!pcm[i]);
    if(midi)midi_input(37u);else key_input(1u);render(pcm);unsigned nz=0;for(unsigned i=0;i<2u*N;i++)nz+=pcm[i]!=0;assert(nz);
    printf("%u %u %u\n",pitch,version,nz);
}
'''


def span(source, begin, end):
    a = source.index(begin)
    return source[a:source.index(end, a)]


def line(source, needle):
    matches = [x for x in source.splitlines() if needle in x]
    if len(matches) != 1:
        raise RuntimeError(f"ambiguous or missing anchor: {needle}")
    return matches[0] + "\n"


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("checkout", type=pathlib.Path)
    p.add_argument("--cc", default="gcc")
    p.add_argument("--expect-defect", action="store_true")
    args = p.parse_args()
    root = args.checkout.resolve()
    core = root / "instruments/voxform"
    source = (core / "fm1_app.c").read_text(encoding="utf-8")
    with tempfile.TemporaryDirectory(prefix="vox-fifo-") as tmp:
        t = pathlib.Path(tmp)
        fragments = [
            span(source, "enum { VOX_EVENT_CAP", "static CydEndpoint endpoint;"),
            span(source, "static volatile uint32_t target_audio_blocks", "static int apply("),
            span(source, "static int16_t next_sample", "static int try_reply"),
            line(source, "if(down&(1u<<k))"),
            line(source, "if(type==0x90u&&md2)"),
        ]
        for i, fragment in enumerate(fragments):
            (t / f"adapter-{i}.inc").write_text(fragment, encoding="utf-8")
        (t / "adapter-keymap.inc").write_text(line(source, "static const uint8_t key_phoneme[27]"), encoding="utf-8")
        (t / "driver.c").write_text(DRIVER, encoding="utf-8")
        exe = t / "driver"
        subprocess.run([args.cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                        "-Wno-unused-function", "-Wno-unused-variable", "-Wno-misleading-indentation",
                        "-pedantic", "-fsanitize=undefined", "-fno-sanitize-recover=all",
                        "-I", str(core), "-I", str(root / "platform/emulator"),
                        str(t / "driver.c"), str(core / "voxform.c"), "-o", str(exe)], check=True)
        for midi, base_pitch, overflow_pitch in [(0, 51, 74), (1, 40, 84)]:
            results = []
            for extra in (0, 1):
                pcm = t / f"{midi}-{extra}.pcm"
                values = tuple(map(int, subprocess.check_output([str(exe), str(midi), str(extra), str(pcm)], text=True).split()))
                results.append((values, pcm.read_bytes()))
            (normal, a), (overflow, b) = results
            if len(a) != 8192 * 4 or len(b) != len(a):
                raise RuntimeError("wrong PCM length")
            x, y = struct.unpack("=8192i", a), struct.unpack("=8192i", b)
            differences = sum(i != j for i, j in zip(x, y))
            expected = (overflow_pitch, 5) if args.expect_defect else (base_pitch, 4)
            if normal[:2] != (base_pitch, 4) or overflow[:2] != expected or not any(x) or bool(differences) != args.expect_defect:
                raise RuntimeError(f"unexpected overflow behavior: {normal}, {overflow}, differing PCM={differences}")
            print(f"{'MIDI' if midi else 'panel'}: pitch {normal[0]} -> {overflow[0]}, revision {normal[1]} -> {overflow[1]}, differing stereo samples {differences}/8192; retry and panic/recovery PASS")


if __name__ == "__main__":
    main()
