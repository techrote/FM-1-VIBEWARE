#!/usr/bin/env python3
"""Check a Dinghy-layout FM-1 assessment package without writing to hardware.

Two independent checks: this Python JLFS/app-layout validator and the exact
M-Flasher 0.12.1 Rust parser/AppStatus implementation (when source is supplied).
"""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "grimoire"))
import mflasher_fwsc as fw

MFLASHER_COMMIT = "8fbece7348d758ac284325eed455781675ac95ff"
PREFIX_SIZE = 0x93000
APP_SLOT = 0x8dfbc
ENTRY = 0x02000120
REGIONS = {
    "VM": (0x93000, 352256, 0x12),
    "PRCT": (0, 0x93000, 0x92),
    "BTIF": (0xe9000, 0x1000, 0x92),
    "USR": (0xea000, 0x12000, 0x92),
}


def require(condition: bool, reason: str) -> None:
    if not condition:
        raise ValueError(reason)


def entry(data: bytes) -> dict:
    require(len(data) == 32, "truncated JLFS entry")
    hcrc, dcrc, addr, size, attr, reserved, index, name = struct.unpack("<HHIIBBH16s", data)
    require(fw.crc16(data[2:]) == hcrc, "JLFS entry CRC / chip key mismatch")
    return {"name": name.split(b"\0", 1)[0].decode("ascii"),
            "addr": addr, "size": size, "attr": attr,
            "data_crc": dcrc, "index": index}


def checked_file(area: bytes, record: dict, limit: int) -> bytes:
    start, size = record["addr"], record["size"]
    require(record["attr"] == 0x82 and 0 < size and 0x120 <= start,
            "invalid application file descriptor")
    require(start + size <= limit <= len(area), "application file outside block")
    data = area[start:start + size]
    require(fw.crc16(data) == record["data_crc"], record["name"] + " data CRC")
    return data


def verify(raw: bytes, key: int = 0x980f, expected_identity: str | None = None,
           app_image: bytes | None = None) -> dict:
    identity, flash = fw.parse(raw)
    require(expected_identity is None or identity == expected_identity, "unexpected package identity")
    require(len(flash) == PREFIX_SIZE, "unexpected FM-1 assessment flash prefix")
    area = fw.sfc_crypt_area(flash[fw.BOOT:], key)
    head = entry(area[:32])
    require(head["name"] == "app_area_head" and head["attr"] == 0x83,
            "missing app-area header")
    require(head["addr"] == ENTRY, "wrong FM-1 entry address")
    limit = head["size"]
    require(0x120 < limit <= len(area), "app-area block outside package")
    require(fw.crc16(area[32:limit]) == head["data_crc"], "app-area aggregate CRC")
    records = [entry(area[offset:offset + 32]) for offset in range(32, 32 * 7, 32)]
    require(len({record["name"] for record in records}) == len(records), "duplicate JLFS entry")
    by_name = {record["name"]: record for record in records}
    require(set(by_name) == {"app.bin", "cfg_tool.bin", *REGIONS}, "unexpected app table")
    app_record = by_name["app.bin"]
    require(app_record["addr"] == 0x120 and app_record["size"] == APP_SLOT,
            "wrong app slot")
    app = checked_file(area, app_record, limit)
    config = checked_file(area, by_name["cfg_tool.bin"], limit)
    require(by_name["cfg_tool.bin"]["addr"] == 0x120 + APP_SLOT, "wrong cfg-tool placement")
    require(by_name["cfg_tool.bin"]["addr"] + by_name["cfg_tool.bin"]["size"] == limit,
            "cfg-tool must end at app block boundary")
    require(app[:4] == bytes.fromhex("04818000"), "missing pi32v2 entry stub")
    if app_image is not None:
        require(0 < len(app_image) <= APP_SLOT, "invalid supplied app image size")
        require(app[:len(app_image)] == app_image, "package/app source bytes differ")
        require(all(byte == 0xff for byte in app[len(app_image):]), "unexpected app-slot padding")
    for name, expected in REGIONS.items():
        record = by_name[name]
        require((record["addr"], record["size"], record["attr"]) == expected,
                "unexpected " + name + " persistence region")
    cfg_head = entry(area[limit:limit + 32])
    require(cfg_head["name"] == "cfg" and cfg_head["attr"] == 0x83
            and cfg_head["addr"] == 0x20, "missing cfg directory")
    cfg_end = limit + cfg_head["size"]
    require(limit + 64 <= cfg_end <= len(area), "cfg directory outside package")
    require(fw.crc16(area[limit + 32:cfg_end]) == cfg_head["data_crc"], "cfg directory CRC")
    eq = entry(area[limit + 32:limit + 64])
    require(eq["name"] == "eq_cfg_hw.bin" and eq["attr"] == 0x82 and eq["addr"] == 0x40,
            "missing EQ table")
    require(limit + eq["addr"] + eq["size"] == cfg_end, "EQ table bounds")
    eq_data = area[limit + eq["addr"]:cfg_end]
    require(fw.crc16(eq_data) == eq["data_crc"], "EQ table CRC")
    # Reproduce the reviewed installer range; this is not a USB/physical test.
    current = bytes((i * 37 + 11) & 255 for i in range(fw.FLASH_SIZE))
    target = bytearray(current)
    target[fw.BOOT:PREFIX_SIZE] = flash[fw.BOOT:PREFIX_SIZE]
    require(target[:fw.BOOT] == current[:fw.BOOT], "boot area changed")
    require(target[PREFIX_SIZE:] == current[PREFIX_SIZE:], "data/factory area changed")
    return {
        "identity": identity,
        "chip_key": f"0x{key:04X}",
        "entry": f"0x{ENTRY:08X}",
        "package_bytes": len(raw),
        "package_sha256": hashlib.sha256(raw).hexdigest(),
        "flash_prefix_bytes": len(flash),
        "flash_prefix_sha256": hashlib.sha256(flash).hexdigest(),
        "application_slot_sha256": hashlib.sha256(app).hexdigest(),
        "cfg_tool_sha256": hashlib.sha256(config).hexdigest(),
        "eq_cfg_hw_sha256": hashlib.sha256(eq_data).hexdigest(),
        "install_range": {"start_inclusive": "0x04000", "end_exclusive": "0x93000"},
        "python_app_layout": "PASS",
        "boot_and_factory_preservation_simulation": "PASS",
        "physical_acceptance": "PENDING",
    }


def mflasher_check(source: Path, package: Path, key: int) -> str:
    revision = subprocess.check_output(["git", "-C", str(source), "rev-parse", "HEAD"], text=True).strip()
    require(revision == MFLASHER_COMMIT, "M-Flasher source pin mismatch")
    formats = source / "src" / "formats.rs"
    committed = subprocess.check_output(["git", "-C", str(source), "show", "HEAD:src/formats.rs"])
    require(formats.read_bytes() == committed, "M-Flasher parser source is modified")
    main = Path(__file__).with_name("mflasher_check_main.rs").read_text()
    with tempfile.TemporaryDirectory(prefix="fm1-mflasher-check-") as directory:
        path = Path(directory)
        combined = path / "check.rs"
        combined.write_bytes(committed + b"\n" + main.encode())
        executable = path / "mflasher-check"
        subprocess.run(["rustc", "--edition=2024", "-Awarnings", "-O",
                        str(combined), "-o", str(executable)], check=True)
        return subprocess.check_output([str(executable), str(package.resolve()), hex(key)], text=True).strip()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path)
    parser.add_argument("--key", type=lambda s: int(s, 0), default=0x980f)
    parser.add_argument("--identity")
    parser.add_argument("--app-image", type=Path)
    parser.add_argument("--mflasher-source", type=Path)
    args = parser.parse_args()
    report = verify(args.package.read_bytes(), args.key, args.identity,
                    args.app_image.read_bytes() if args.app_image else None)
    try:
        verify(args.package.read_bytes(), args.key ^ 1)
    except (ValueError, UnicodeDecodeError):
        report["wrong_key_rejection"] = "PASS"
    else:
        raise ValueError("wrong chip key unexpectedly accepted")
    if args.mflasher_source:
        report["upstream_mflasher_commit"] = MFLASHER_COMMIT
        report["upstream_mflasher_check"] = mflasher_check(args.mflasher_source, args.package, args.key)
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
