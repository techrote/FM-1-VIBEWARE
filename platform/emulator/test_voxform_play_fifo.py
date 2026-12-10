#!/usr/bin/env python3
"""Serialized actual-planner PLAY admission regression; not target IRQ or PCM evidence."""
import argparse
import pathlib
import subprocess
import tempfile

DRIVER = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "voxform.h"
typedef struct { unsigned unused; } VwRate;
typedef struct { unsigned unused; } CydState;
#define RING_PUBLISH() ((void)0)
#define BTN_PLAY 0
#include "adapter.inc"
static void play(void){unsigned buttons=1u<<BTN_PLAY;
#include "play.inc"
}
static void same_plan(const vf_plan *a,const vf_plan *b){
    assert(a->count==b->count&&a->truncated==b->truncated);
    for(unsigned i=0;i<a->count;i++){
        const vf_segment *x=&a->segments[i],*y=&b->segments[i];
        assert(x->phoneme==y->phoneme&&x->stress==y->stress&&x->pitch_semitones==y->pitch_semitones&&x->duration_ms==y->duration_ms);
    }
}
int main(int argc,char **argv){
    assert(argc==5);unsigned preset=(unsigned)atoi(argv[1]);
    unsigned wrap=(unsigned)atoi(argv[2]),cut=(unsigned)atoi(argv[3]),old=(unsigned)atoi(argv[4]);
    uint32_t start=wrap?UINT32_MAX-1u:0u;
    desired.preset=(uint8_t)preset;desired.panic_cutoff=start;event_read=event_write=start;
    if(cut){wake();assert(queue_phoneme(VF_PH_AA,1));panic_now();}
    for(unsigned i=0;i<VOX_EVENT_CAP;i++){wake();assert(queue_phoneme((uint8_t)(VF_PH_AA+i),1));}
    assert(!event_space());
    uint32_t version=desired.version,slot=command_slot,r=event_read,w=event_write;
    unsigned char before[sizeof events],published[sizeof commands];
    memcpy(before,events,sizeof events);memcpy(published,commands,sizeof commands);
    play();
    assert(event_read==r&&event_write==w&&event_overflow==1u&&!memcmp(before,events,sizeof events));
    assert(desired.version==version+old&&command_slot==(slot^old));
    if(!old)assert(!memcmp(published,commands,sizeof commands));
    retire_prepanic(desired.panic_cutoff);event_read++;
    assert(event_space());version=desired.version;play();
    assert(event_write==w+1u&&event_overflow==1u&&desired.version==version+1u);
    vf_plan expected;assert(vf_plan_text(&expected,phrase_bank[preset])==0&&vf_plan_valid(&expected));
    const VoxEvent *e=&events[w%VOX_EVENT_CAP];assert(e->type==EV_PLAN);same_plan(&expected,&e->plan);
    panic_now();assert(desired.panic&&event_space());w=event_write;play();
    assert(!desired.panic&&event_write==w+1u&&event_overflow==1u);
    same_plan(&expected,&events[w%VOX_EVENT_CAP].plan);
    retire_prepanic(desired.panic_cutoff);assert(event_read==w);
    puts("refusal, accepted-plan retry, panic-cutoff restart PASS");
}
'''


def span(s, a, b):
    i = s.index(a)
    return s[i:s.index(b, i)]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('checkout', type=pathlib.Path)
    p.add_argument('--cc', default='gcc')
    p.add_argument('--expect-defect', action='store_true')
    a = p.parse_args()
    core = a.checkout.resolve() / 'instruments/voxform'
    s = (core / 'fm1_app.c').read_text(encoding='utf-8')
    play = [x for x in s.splitlines() if 'if(buttons&(1u<<BTN_PLAY))' in x]
    assert len(play) == 1
    with tempfile.TemporaryDirectory(prefix='vox-play-') as d:
        t = pathlib.Path(d)
        (t / 'adapter.inc').write_text(span(s,'enum { VOX_EVENT_CAP','static CydEndpoint endpoint;') + span(s,'static volatile uint32_t target_audio_blocks','static int apply('), encoding='utf-8')
        (t / 'play.inc').write_text(play[0]+'\n', encoding='utf-8')
        (t / 'driver.c').write_text(DRIVER, encoding='utf-8')
        exe = t / 'driver'
        subprocess.run([a.cc,'-std=c11','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-pedantic','-fsanitize=undefined','-fno-sanitize-recover=all','-I',str(core),str(t/'driver.c'),str(core/'voxform.c'),'-o',str(exe)],check=True)
        for preset in range(4):
            for wrap in range(2):
                for cut in range(2):
                    subprocess.run([str(exe),str(preset),str(wrap),str(cut),str(int(a.expect_defect))],check=True)
    print('16/16 cases: four presets, wrap/nonwrap, pending panic cutoff/noncutoff')


if __name__ == '__main__':
    main()
