#!/usr/bin/env python3
"""Independent M-Flasher 0.12.1 package envelope checker.

The build command wraps already prepared flash-prefix bytes for contract tests.
Production firmware uses pinned Dinghy tools/fm1pkg_make.py; this module neither
links an application nor turns arbitrary bytes into a bootable firmware.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
from pathlib import Path

BLOCK = 0x30
KEEP = 0x2F
BOOT = 0x4000
SECTOR = 0x1000
FLASH_SIZE = 0x100000


def crc16(data: bytes) -> int:
    crc = 0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ (0x1021 if crc & 0x8000 else 0)) & 0xffff
    return crc


def enc(data: bytes, key: int = 0xffff) -> bytes:
    out = bytearray()
    for b in data:
        out.append(b ^ (key & 0xff))
        key = ((key << 1) ^ (0x1021 if key & 0x8000 else 0)) & 0xffff
    return bytes(out)


def sfc_crypt_area(data: bytes, key: int, base_off: int = 0) -> bytes:
    """Symmetric SFC transform, with offsets relative to the app area."""
    if not 0 <= key <= 0xffff:
        raise ValueError("chip key must be 16-bit")
    if base_off < 0 or base_off % 32 or len(data) % 32:
        raise ValueError("SFC area must have nonnegative 32-byte aligned bounds")
    out = bytearray()
    for rel in range(0, len(data), 32):
        off = base_off + rel
        out += enc(data[rel:rel + 32], key ^ ((off >> 2) & 0xffff))
    return bytes(out)


def chip_key_from_backup_json(path: str) -> int:
    meta = json.loads(Path(path).read_text())
    raw = meta.get("chip key") if isinstance(meta, dict) else None
    if not isinstance(raw, str) or not raw.startswith("0x"):
        raise ValueError("M-Flasher backup metadata has no chip key")
    key = int(raw, 16)
    if not 0 <= key <= 0xffff:
        raise ValueError("invalid chip key")
    return key


def _identity_bytes(identity: str) -> bytes:
    try:
        encoded = identity.encode("ascii")
    except UnicodeEncodeError as exc:
        raise ValueError("identity must be ASCII") from exc
    model, sep, version = identity.rpartition("_")
    if not sep or not version or model not in ("FM-1", "MiniFM"):
        raise ValueError("identity must target FM-1/MiniFM with a version")
    if not 1 <= len(encoded) <= 20 or any(b < 32 or b > 126 for b in encoded):
        raise ValueError("identity must contain at most 20 printable ASCII characters")
    if any((b + i + 1) & 255 == 0x7d for i, b in enumerate(encoded)):
        raise ValueError("identity collides with the unused marker")
    return encoded


def _flash_bounds(flash: bytes) -> None:
    if not BOOT < len(flash) <= FLASH_SIZE or len(flash) % SECTOR:
        raise ValueError("flash.bin must exceed the boot area, fit 1 MiB, and be 4 KiB aligned")


def package(identity: str, flash: bytes) -> bytes:
    ident = _identity_bytes(identity)
    _flash_bounds(flash)
    # Match the actual UFW table: type at 0, index at 2, data CRC at 4.
    # Payload at 0x400 also keeps the unweaving sentinel probe in FF padding.
    offset = 0x400
    total = offset + len(flash)
    entry = bytearray(0x50)
    struct.pack_into("<HHHHIII", entry, 0, 0, 0, crc16(flash), 0,
                     offset, len(flash), len(flash))
    entry[0x40:0x49] = b"flash.bin"
    listing = enc(entry)
    head = bytearray(0x40)
    struct.pack_into("<IH", head, 4, total, 1)
    struct.pack_into("<HHH", head, 10, 4, 0x200, 0)
    head[16:22] = b"AC791N"
    struct.pack_into("<H", head, 2, crc16(listing))
    struct.pack_into("<H", head, 0, crc16(head[2:]))
    image = bytearray(b"\xff" * total)
    image[:0x40] = enc(head)
    image[0x40:0x90] = listing
    image[offset:] = flash
    raw = bytearray()
    for i in range(20):
        raw += image[i * KEEP:(i + 1) * KEEP]
        raw.append((ident[i] + i + 1) & 255 if i < len(ident) else 0x7d)
    raw += image[20 * KEEP:]
    return bytes(raw)


def parse(raw: bytes) -> tuple[str, bytes]:
    if len(raw) < 0x1000:
        raise ValueError("too short")
    n = 0
    while n < 20 or raw[n * BLOCK + KEEP] == 0x7d:
        n += 1
        if (n + 1) * BLOCK > len(raw):
            raise ValueError("bad woven identity")
    ident = bytearray()
    for i in range(n):
        marker = raw[i * BLOCK + KEEP]
        if marker == 0x7d:
            break
        ident.append((marker - i - 1) & 255)
    try:
        identity = ident.decode("ascii")
    except UnicodeDecodeError as exc:
        raise ValueError("identity must be ASCII") from exc
    _identity_bytes(identity)
    image = b"".join(raw[i * BLOCK:i * BLOCK + KEEP] for i in range(n)) + raw[n * BLOCK:]
    head = enc(image[:0x40])
    if crc16(head[2:]) != struct.unpack_from("<H", head, 0)[0]:
        raise ValueError("header CRC")
    total = struct.unpack_from("<I", head, 4)[0]
    if total != len(image):
        raise ValueError("image length")
    count = struct.unpack_from("<H", head, 8)[0]
    list_end = 0x40 + 0x50 * count
    if not count or list_end > len(image):
        raise ValueError("file list outside image")
    listing = image[0x40:list_end]
    if crc16(listing) != struct.unpack_from("<H", head, 2)[0]:
        raise ValueError("list CRC")
    files = {}
    ranges = []
    for i in range(count):
        entry = enc(listing[i * 0x50:(i + 1) * 0x50])
        typ = struct.unpack_from("<H", entry, 0)[0]
        dcrc = struct.unpack_from("<H", entry, 4)[0]
        off, size = struct.unpack_from("<II", entry, 8)
        if off < list_end or off + size > len(image):
            raise ValueError("file outside image")
        try:
            name = entry[0x40:].split(b"\0", 1)[0].decode("ascii")
        except UnicodeDecodeError as exc:
            raise ValueError("invalid filename") from exc
        if not name or name in files:
            raise ValueError("duplicate or empty filename")
        if any(off < end and start < off + size for start, end in ranges):
            raise ValueError("overlapping files")
        ranges.append((off, off + size))
        data = image[off:off + size]
        if crc16(data) != dcrc:
            raise ValueError("file CRC: " + name)
        files[name] = (typ, data)
    found = files.get("flash.bin")
    if found is None or found[0] != 0:
        raise ValueError("no flash.bin")
    _flash_bounds(found[1])
    return identity, found[1]


def main() -> None:
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    build = sub.add_parser("build", help="envelope contract tests only")
    build.add_argument("flash")
    build.add_argument("out")
    build.add_argument("--identity", default="FM-1_GRIMOIRE-P0")
    verify = sub.add_parser("verify", help="check envelope, not bootability")
    verify.add_argument("package")
    args = ap.parse_args()
    if args.cmd == "build":
        flash = Path(args.flash).read_bytes()
        raw = package(args.identity, flash)
        identity, again = parse(raw)
        if again != flash:
            raise ValueError("roundtrip mismatch")
    else:
        raw = Path(args.package).read_bytes()
        identity, flash = parse(raw)
    manifest = {
        "identity": identity,
        "flash_bytes": len(flash),
        "flash_sha256": hashlib.sha256(flash).hexdigest(),
        "package_bytes": len(raw),
        "package_sha256": hashlib.sha256(raw).hexdigest(),
        "scope": "envelope only; application integrity, target build and hardware remain separate",
    }
    if args.cmd == "build":
        Path(args.out).write_bytes(raw)
        Path(args.out + ".json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(json.dumps(manifest, indent=2))


if __name__ == "__main__":
    main()
