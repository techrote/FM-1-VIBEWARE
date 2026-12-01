#!/usr/bin/env python3
"""Read target symbols and emulator memory dumps without claiming hardware timing."""
import argparse
import json
import re
from pathlib import Path

# Pins used by target.py. These constants describe that emulator and linker script.
# fm1-emu 736aded6: crates/fm1-soc/src/periph.rs, FRAME_T4=544, T4_HZ=24000000;
# crates/fm1-emu/src/main.rs: Options.strict remains false; CPU0 soc.advance(1).
# Dinghy 92f17b2: firmware/app.ld and firmware/hal/fm1_time.h.
TIMER_HZ = 24_000_000
FRAME_TIMER_TICKS = 544
MODEL_CPU_HZ = 240_000_000
COUNTERS = (
    "target_audio_blocks", "target_audio_max_ticks",
    "target_audio_max_ticks_frames", "target_audio_max_frames",
    "target_event_overflows", "target_input_rejected",
    "target_events_processed", "target_audio_peak",
)
REGIONS = {
    "XIP": (0x02000120, 0x8DFBC),
    "RAMTEXT": (0x01C00000, 0x6000),
    "RAM": (0x01C08000, 96 * 1024),
    "POOL": (0x01C20000, 0x54000),
    "NOINIT": (0x01C7C000, 0x3D50),
}

def symbols(text):
    result = {}
    for line in text.splitlines():
        match = re.fullmatch(r"\s*([0-9a-fA-F]+)\s+([A-Za-z])\s+(\S+)\s*", line)
        if not match:
            continue
        address, kind, name = match.groups()
        # Lowercase nm kinds are translation-unit-local symbols. Different C
        # objects may legitimately repeat names such as midi_millihz. This
        # evidence ABI only uses exported counters and absolute linker symbols.
        if kind.islower():
            continue
        if name in result:
            raise ValueError("duplicate symbol: " + name)
        result[name] = int(address, 16)
    return result

def dump_args(symbols_text):
    table = symbols(symbols_text)
    missing = [name for name in COUNTERS if name not in table]
    if missing:
        raise ValueError("missing target counters: " + ", ".join(missing))
    addresses = [table[name] for name in COUNTERS]
    if any(address % 4 for address in addresses):
        raise ValueError("unaligned counter")
    low, high = min(addresses), max(addresses) + 4
    if high - low > 16 * 1024:
        raise ValueError("counter span unexpectedly large")
    return ["--dump", hex(low), str((high - low) // 4)]

def dump_words(text):
    result = {}
    for line in text.splitlines():
        match = re.fullmatch(r"\s*0x([0-9a-fA-F]+):\s+((?:[0-9a-fA-F]{8}\s*)+)\s*", line)
        if not match:
            continue
        base = int(match.group(1), 16)
        for index, word in enumerate(match.group(2).split()):
            address = base + index * 4
            if address in result:
                raise ValueError("duplicate dump address")
            result[address] = int(word, 16)
    return result

def case_evidence(log_text, symbols_text):
    table = symbols(symbols_text)
    dump_args(symbols_text)  # Verify the exact expected ABI before reading values.
    memory = dump_words(log_text)
    missing = [name for name in COUNTERS if table[name] not in memory]
    if missing:
        raise ValueError("incomplete emulator dump: " + ", ".join(missing))
    values = {name: memory[table[name]] for name in COUNTERS}
    blocks = values["target_audio_blocks"]
    ticks = values["target_audio_max_ticks"]
    frames = values["target_audio_max_ticks_frames"]
    maximum_frames = values["target_audio_max_frames"]
    if not blocks or not ticks or not frames or frames > maximum_frames:
        raise ValueError("invalid or inactive callback measurements")
    if maximum_frames != 256:
        raise ValueError("callback frame count differs from pinned HALF_FRAMES")
    if values["target_event_overflows"]:
        raise ValueError("actual target event queue overflow")
    if values["target_audio_peak"] > 32767:
        raise ValueError("target callback exceeded Q15 output contract")
    period = frames * FRAME_TIMER_TICKS
    return {
        "counter_values": values,
        "counter_addresses": {name: hex(table[name]) for name in COUNTERS},
        "callback_elapsed_model_us": ticks * 1_000_000 / TIMER_HZ,
        "callback_frames_at_maximum": frames,
        "model_callback_period_ticks": period,
        "callback_fraction_of_model_period": ticks / period,
        "callback_within_model_period": ticks < period,
        "model": {
            "cpu_clock_hz": MODEL_CPU_HZ,
            "timer4_hz": TIMER_HZ,
            "dac_timer_ticks_per_frame": FRAME_TIMER_TICKS,
            "dac_frames_per_model_second": TIMER_HZ / FRAME_TIMER_TICKS,
            "wav_header_rate_hz": 44100,
            "cpu_cost": "one CPU0 instruction advances one model clock tick",
            "strict_cost_alignment_cache_model": False,
            "scope": "callback elapsed model time, including nested interrupts; outer audio ISR work excluded",
            "limitations": "No hardware CPU-load, deadline, latency or thermal claim. FM1_STRICT only selects timed LCD in this pinned CLI.",
        },
    }

def resource_evidence(size_text, symbols_text):
    table = symbols(symbols_text)
    sections = []
    for line in size_text.splitlines():
        match = re.fullmatch(r"\s*(\.\S+)\s+(0x[0-9a-fA-F]+|[0-9]+)\s+(0x[0-9a-fA-F]+|[0-9]+)\s*", line)
        if not match:
            continue
        name, length, address = match.groups()
        number = lambda value: int(value, 16) if value.startswith("0x") else int(value, 10)
        sections.append({"name": name, "bytes": number(length), "address": number(address)})
    if not sections:
        raise ValueError("no linked section sizes")
    regions = {}
    classified = set()
    for name, (origin, capacity) in REGIONS.items():
        members = []
        for index, section in enumerate(sections):
            if not section["bytes"]:
                continue
            address, end = section["address"], section["address"] + section["bytes"]
            if origin <= address < origin + capacity:
                if end > origin + capacity:
                    raise ValueError("section exceeds linker region: " + section["name"])
                members.append(section)
                classified.add(index)
        regions[name] = {
            "origin": hex(origin), "capacity_bytes": capacity,
            "section_bytes": sum(item["bytes"] for item in members),
            "linked_span_bytes": max((item["address"] + item["bytes"] - origin for item in members), default=0),
            "sections": [item["name"] for item in members],
        }
    unknown = [item["name"] for index, item in enumerate(sections)
               if item["bytes"] and item["address"] and index not in classified]
    if unknown:
        raise ValueError("unclassified allocated sections: " + ", ".join(unknown))
    stacks = {}
    for label, guard, low, top in (
        ("user", "_guard0", "_ustack_lo", "_ustack_top"),
        ("supervisor", "_guard1", "_sstack_lo", "_sstack_top"),
    ):
        if any(name not in table for name in (guard, low, top)):
            raise ValueError("missing linker stack reservation")
        if not table[guard] < table[low] < table[top]:
            raise ValueError("invalid linker stack reservation")
        stacks[label] = {
            "low": hex(table[low]), "top": hex(table[top]),
            "reservation_bytes": table[top] - table[low],
            "guard_bytes": table[low] - table[guard],
            "high_water_bytes": None, "high_water_status": "NOT MEASURED",
        }
    return {
        "sections": sections, "regions": regions, "stacks": stacks,
        "static_ram_section_bytes": sum(regions[name]["section_bytes"] for name in ("RAM", "POOL", "NOINIT")),
        "ram_code_section_bytes": regions["RAMTEXT"]["section_bytes"],
        "scope": "linked sections and reserved address ranges; no runtime stack high-water or physical RAM measurement",
    }

def self_test():
    table = "\n".join(f"{0x1c08000+i*4:08x} B {name}" for i, name in enumerate(COUNTERS))
    table += "\n01c74000 A _guard0\n01c74100 A _ustack_lo\n01c7a000 A _ustack_top\n01c7a000 A _guard1\n01c7a100 A _sstack_lo\n01c7c000 A _sstack_top\n"
    log = "dump 0x01c08000 (8 words):\n  0x01c08000: 00000064 00011000 00000100 00000100 00000000 00000002 00000011 00002000\n"
    assert dump_args(table) == ["--dump", "0x1c08000", "8"]
    local_symbols = "02002000 t midi_millihz\n02003000 t midi_millihz\n"
    assert symbols(table + local_symbols) == symbols(table)
    try:
        symbols(table + "01c09000 B target_audio_blocks\n")
    except ValueError:
        pass
    else:
        raise AssertionError("duplicate exported counter accepted")
    case = case_evidence(log, table)
    assert case["callback_fraction_of_model_period"] == 0.5
    assert not case["model"]["strict_cost_alignment_cache_model"]
    resource = resource_evidence(".text 4096 33554720\n.data 32 29392896\n.bss 64 29392928\n", table)
    assert resource["static_ram_section_bytes"] == 96
    assert resource["stacks"]["user"]["reservation_bytes"] == 24320
    for bad in (log.replace("00000000 00000002", "00000001 00000002"),
                log.replace("00002000", ""), log + log):
        try:
            case_evidence(bad, table)
        except ValueError:
            pass
        else:
            raise AssertionError("malformed/overflow evidence accepted")
    print("target evidence parser PASS (synthetic parser tests; not target execution)")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--symbols", type=Path)
    parser.add_argument("--size", type=Path)
    parser.add_argument("--log", type=Path)
    parser.add_argument("--test", action="store_true")
    args = parser.parse_args()
    if args.test:
        self_test()
        return
    if not args.symbols or not args.size:
        parser.error("--symbols and --size required")
    text = args.symbols.read_text()
    result = {"resources": resource_evidence(args.size.read_text(), text)}
    if args.log:
        result["case"] = case_evidence(args.log.read_text(), text)
    print(json.dumps(result, indent=2))

if __name__ == "__main__":
    main()
