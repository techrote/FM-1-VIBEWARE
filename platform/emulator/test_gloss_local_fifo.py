#!/usr/bin/env python3
"""Actual target excerpts and speech cores; serialized host only, not IRQ/USB."""
import argparse
import pathlib
import struct
import subprocess
import tempfile

DRIVER = r'''
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gloss.h"
#include "rate.h"
#define RING_PUBLISH() ((void)0)
static uint32_t fm1_ticks(void){return 0;}
typedef struct { uint8_t values[8],preset,note,gate,meters[6],output_peak; uint16_t revision; } CydState;
#include "part0.inc"
#include "part1.inc"
#include "part2.inc"
static void key_input(uint32_t down){
#include "part3.inc"
}
static void midi_input(uint8_t md1){ unsigned type=0x90u;uint8_t md2=100;
#include "part4.inc"
}
#define BTN_GLO 0
#define BTN_PLAY 1
static void button_input(uint32_t buttons){
#include "part5.inc"
#include "part6.inc"
}
static void input(unsigned route){switch(route){case 0:key_input(1u<<26);break;case 1:midi_input(84);break;case 2:button_input(1u<<BTN_GLO);break;case 3:button_input(1u<<BTN_PLAY);break;default:abort();}}
#define N 8192u
static void render(int32_t *pcm){memset(pcm,0,2u*N*sizeof *pcm);app_audio(pcm,N);}
int main(int argc,char **argv){
    if(argc!=5)return 2;
    unsigned route=(unsigned)atoi(argv[1]),extra=(unsigned)atoi(argv[2]),preset=(unsigned)atoi(argv[3]);
    desired.preset=(uint8_t)preset;publish();key_input(15u);
    assert(event_write==4u&&event_read==0u);
    if(extra)input(route);
    assert(event_write==4u&&event_read==0u&&event_overflow==extra);
    unsigned root=desired.root,inv=desired.inventory,version=desired.version;
    FILE *f=fopen(argv[4],"wb");assert(f);
    int32_t pcm[2u*N];unsigned nonzero=0;
    for(unsigned i=0;i<4;i++){render(pcm);assert(applied_version==version&&observations[observation_slot].note==root&&observations[observation_slot].values[7]==inv);assert(fwrite(pcm,sizeof pcm,1,f)==1u);for(unsigned j=0;j<2u*N;j++)nonzero+=pcm[j]!=0;}
    assert(nonzero);assert(!fclose(f));assert(event_read==event_write);
    input(route);assert(event_write-event_read==1u);render(pcm);assert(event_read==event_write);
    assert(desired.version==version+1u);
    if(route==0)assert(desired.root==68u);if(route==1)assert(desired.root==84u);if(route==2)assert(desired.inventory==(extra&&inv==42u?85u:42u));
    panic_now();render(pcm);for(unsigned i=0;i<2u*N;i++)assert(!pcm[i]);
    input(route);render(pcm);unsigned nz=0;for(unsigned i=0;i<2u*N;i++)nz+=pcm[i]!=0;assert(nz);
    printf("%u %u %u\n",root,inv,version);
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
    core = root / "instruments/glossolalia"
    source = (core / "fm1_app.c").read_text(encoding="utf-8")
    with tempfile.TemporaryDirectory(prefix="gloss-fifo-") as tmp:
        t = pathlib.Path(tmp)
        fragments = [span(source, "enum { GLOSS_EVENT_CAP", "static CydEndpoint endpoint;"),
                     span(source, "static volatile uint32_t target_audio_blocks", "static int apply("),
                     span(source, "static int16_t next_sample", "static int try_reply")]
        fragments += [line(source, needle) for needle in ("if(down&(1u<<k))", "if(type==0x90u&&md2)", "if(buttons&(1u<<BTN_GLO))", "if(buttons&(1u<<BTN_PLAY))")]
        for i, fragment in enumerate(fragments):
            (t / f"part{i}.inc").write_text(fragment, encoding="utf-8")
        (t / "driver.c").write_text(DRIVER, encoding="utf-8")
        exe = t / "driver"
        subprocess.run([args.cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function", "-Wno-unused-variable", "-Wno-misleading-indentation", "-pedantic", "-fsanitize=undefined", "-fno-sanitize-recover=all", "-I", str(core), "-I", str(root / "platform/emulator"), str(t / "driver.c"), str(core / "gloss.c"), str(core.parent / "voxform/voxform.c"), "-o", str(exe)], check=True)
        import hashlib
        for preset in range(3):
            for route in range(4):
                results = []
                for extra in (0, 1):
                    pcm = t / f"{preset}-{route}-{extra}.pcm"
                    values = tuple(map(int, subprocess.check_output([str(exe), str(route), str(extra), str(preset), str(pcm)], text=True).split()))
                    results.append((values, pcm.read_bytes()))
                (normal, a), (overflow, b) = results
                if len(a) != 65536 * 4 or len(b) != len(a):
                    raise RuntimeError("wrong PCM length")
                differences = sum(i != j for i, j in zip(struct.unpack("=65536i", a), struct.unpack("=65536i", b)))
                expected = [(68,0,5),(84,0,5),(45,42,5),(45,0,5)][route] if args.expect_defect else (45,0,4)
                if normal != (45,0,4) or overflow != expected or bool(differences) != (args.expect_defect and route < 2):
                    raise RuntimeError(f"unexpected overflow: {preset=} {route=} {normal=} {overflow=} {differences=}")
                print(f"{preset=} {route=} {normal=} {overflow=} {differences=}/65536 baseline={hashlib.sha256(a).hexdigest()}")


if __name__ == "__main__":
    main()
