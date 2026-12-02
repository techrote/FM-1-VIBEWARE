#!/usr/bin/env python3
"""Host witness of actual patched Dinghy functions, not physical qualification."""
import argparse
import hashlib
import json
import re
import subprocess
import tempfile
from pathlib import Path

DINGHY = "92f17b28f2d05f2f78fd1b160b58475d518902c8"
UPSTREAM = {
    "firmware/src/platform.c": "dbd8b685ab01dc92ef6571293851ec9c42795677",
    "firmware/src/recovery.c": "8f7d068fc6f08a8e59b99978c23c7040bcab3822",
    "firmware/src/bootguard.h": "4e8dcb11ad81e554c497e717e990d1bbc6d14b61",
    "firmware/hal/fm1_flash_map.h": "7afb973b467bb750f6c4fb7ec53581b6cd33a80f",
}

def function(text, name):
    m = re.search(r"static (?:void|int) " + re.escape(name) + r"\(void\)\s*\{", text)
    if not m:
        raise ValueError("missing function " + name)
    start = text.index("{", m.start())
    depth = 1
    for end in range(start + 1, len(text)):
        depth += (text[end] == "{") - (text[end] == "}")
        if depth == 0:
            return text[m.start():end + 1]
    raise ValueError("unterminated function " + name)

PRELUDE = r"""
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "bootguard.h"
#include "fm1_flash_map.h"
static uint32_t fm1_ms, ota_sessions, cleanups, uboot_calls, wdt_calls;
static uint32_t identity_polls, retries, rescue_polls, audio_stops, detaches, delays;
static uint8_t flash_ok;
static int32_t master_q12 = 2048, adc_value = -1;
static bootguard_t bootguard;
static struct { unsigned ota_req, uboot_req; } usb;
static void fm1_wdt_feed(void) { ++wdt_calls; }
static void usb_retry(uint32_t ms) { (void)ms; ++retries; }
static void ota_service(void) { ++identity_polls; }
static int ota_session(void) { ++ota_sessions; return 0; }
static int ota_boot_cleanup(void) { ++cleanups; return 0; }
static void fm1_audio_stop(void) { ++audio_stops; }
static void usb_detach(void) { ++detaches; }
static void fm1_delay_ms(unsigned ms) { assert(ms == 30); ++delays; }
static void fm1_enter_uboot(void) { ++uboot_calls; }
static int32_t fm1_adc_read(unsigned input) { assert(input == 0); return adc_value; }
static void recovery_poll(void) { ++rescue_polls; }
#define lcd_fill(...) ((void)0)
#define draw_text_box(...) ((void)0)
#define FM1_ADC_MASTER 0
#define FS 44100u
#define HALF_FRAMES 256u
#define FM1_TICKS_PER_US 24u
"""

TEST = r"""
int main(void) {
    bootguard_t b = {0};
    assert(bootguard_begin(&b) == BOOT_NORMAL);
    assert(bootguard_begin(&b) == BOOT_NORMAL);
    assert(bootguard_begin(&b) == BOOT_RECOVERY);
    assert(bootguard_begin(&b) == BOOT_ROM);
    assert(!b.pending && !b.failed);
    assert(bootguard_manual(1u));
    assert(!bootguard_manual(0u) && !bootguard_manual(3u));
    assert(FL_JEDEC_OK(0x856014u) && FL_JEDEC_OK(0xB36014u));
    assert(!FL_JEDEC_OK(0x123456u));
    assert(FL_GUARD(0xE0000u, 4096u) && FL_GUARD(0xE4000u, 4096u));
    assert(!FL_GUARD(0u, 4096u) && !FL_GUARD(0x4000u, 4096u));
    assert(!FL_GUARD(0xE5000u, 4096u));
    assert(!FL_GUARD(0xFFFFFFF0u, 0x100u));
    /* Compile the actual source functions with hardware effects mocked. */
    for (unsigned known = 0; known < 2; ++known) {
        flash_ok = (uint8_t)known;
        ota_sessions = 0; usb.ota_req = 1; usb.uboot_req = 0;
        platform_poll();
        assert(!usb.ota_req);
        assert(ota_sessions == (known && !VIBEWARE_MFLASHER_ONLY));
        ota_sessions = 0; usb.ota_req = 1;
        recovery_step();
        assert(!usb.ota_req);
        assert(ota_sessions == (known && !VIBEWARE_MFLASHER_ONLY));
    }
    assert(identity_polls == 4 && retries == 4 && wdt_calls == 2 && rescue_polls == 2);
    usb.ota_req = 0; usb.uboot_req = 1;
    platform_poll();
    assert(uboot_calls == 1 && audio_stops == 1 && detaches == 1 && delays == 1);
    recovery_step();
    assert(uboot_calls == 2 && detaches == 2 && delays == 2);
    assert(!bootguard.pending && !bootguard.failed);
    usb.uboot_req = 0;
    bootguard.pending = 1; fm1_ms = 30000u;
    platform_poll();
    assert(!bootguard.pending);
    startup_cleanup();
    assert(cleanups == !VIBEWARE_MFLASHER_ONLY);
    adc_value = 0;
    for (unsigned i = 0; i < 2048; ++i) platform_poll();
    assert(master_q12 >= 0 && master_q12 <= 1);
    adc_value = 1023;
    for (unsigned i = 0; i < 2048; ++i) platform_poll();
    assert(master_q12 >= 4000 && master_q12 <= 4096);
    for (int32_t q = -32767; q <= 32767; ++q) {
        int32_t o[1] = {q};
        output_scale(o, 0);
        assert(o[0] == q * 128);
    }
#if VIBEWARE_MFLASHER_ONLY
    vw_audio_record(80u);
    assert(vw_audio_callback_count == 1u && vw_audio_last_us == 3u);
    assert(vw_audio_worst_us == 3u && !vw_audio_over_budget);
    vw_audio_record(VW_AUDIO_BUDGET_TICKS);
    assert(!vw_audio_over_budget);
    vw_audio_record(VW_AUDIO_BUDGET_TICKS + 1u);
    assert(vw_audio_over_budget == 1u && vw_audio_callback_count == 3u);
    uint32_t worst = vw_audio_worst_us;
    vw_audio_record((uint32_t)(15u - (UINT32_MAX - 8u)));
    assert(vw_audio_last_us == 1u && vw_audio_worst_us == worst);
    vw_audio_callback_count = vw_audio_over_budget = UINT32_MAX;
    vw_audio_record(VW_AUDIO_BUDGET_TICKS + 100u);
    assert(vw_audio_callback_count == UINT32_MAX && vw_audio_over_budget == UINT32_MAX);
#endif
    printf("runtime mode %u PASS: recovery/identity/watchdog/write guards, master bounds, 65535 output values\n",
           (unsigned)VIBEWARE_MFLASHER_ONLY);
    return 0;
}
"""

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dinghy", type=Path)
    ap.add_argument("--cc", default="cc")
    args = ap.parse_args()
    root = args.dinghy.resolve()
    rev = subprocess.check_output(["git", "-C", str(root), "rev-parse", "HEAD"], text=True).strip()
    if rev != DINGHY:
        raise SystemExit("Dinghy revision mismatch")
    for rel, sha in UPSTREAM.items():
        data = subprocess.check_output(["git", "-C", str(root), "show", DINGHY + ":" + rel])
        digest = hashlib.sha1(b"blob " + str(len(data)).encode() + b"\0" + data).hexdigest()
        if digest != sha:
            raise SystemExit("upstream blob mismatch: " + rel)
    platform = (root / "firmware/src/platform.c").read_text()
    recovery = (root / "firmware/src/recovery.c").read_text()
    if '#define VIBEWARE_MFLASHER_ONLY 0' not in platform:
        raise SystemExit("missing explicit assessment-only switch")
    cleanup = re.search(r"if \(!VIBEWARE_MFLASHER_ONLY\)\s+ota_boot_cleanup\(\);", platform)
    scaling = re.search(r"o\[i\] \*= 128;", platform)
    if not cleanup or not scaling or '"USE M-FLASHER"' not in recovery:
        raise SystemExit("runtime.patch incomplete")
    telemetry = re.search(r"#if VIBEWARE_MFLASHER_ONLY\n/\* Callback-only[\s\S]+?\n#endif", platform)
    if not telemetry or "vw_audio_record(fm1_ticks() - vw_callback_started);" not in platform:
        raise SystemExit("callback telemetry missing")
    code = PRELUDE + "\n" + telemetry.group(0) + "\n" + function(platform, "platform_poll") + "\n" + function(recovery, "recovery_step")
    code += "\nstatic void startup_cleanup(void) { " + cleanup.group(0) + " }\n"
    code += "\nstatic void output_scale(int32_t *o, unsigned i) { " + scaling.group(0) + " }\n" + TEST
    with tempfile.TemporaryDirectory(prefix="fm1-runtime-") as temporary:
        work = Path(temporary)
        source = work / "witness.c"
        source.write_text(code)
        for mode in (0, 1):
            binary = work / ("witness-" + str(mode))
            subprocess.run([args.cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-pedantic",
                            "-fsanitize=undefined", "-fno-sanitize-recover=all",
                            "-DVIBEWARE_MFLASHER_ONLY=" + str(mode),
                            "-I" + str(root / "firmware/src"), "-I" + str(root / "firmware/hal"),
                            str(source), "-o", str(binary)], check=True)
            subprocess.run([str(binary)], check=True)
    print(json.dumps({"kind": "host-source-control-flow", "compiler": args.cc,
                      "dinghy": DINGHY, "modes": [0, 1], "physical": "NOT RUN",
                      "platform_sha256": hashlib.sha256(platform.encode()).hexdigest(),
                      "recovery_sha256": hashlib.sha256(recovery.encode()).hexdigest()}))

if __name__ == "__main__":
    main()
