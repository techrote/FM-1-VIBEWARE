#!/usr/bin/env python3
"""Deterministic M-Flasher .fwsc wrapper/validator for Grimoire delivery.

This does NOT encrypt or relocate a target. Input flash.bin must already be a
valid FM-1 flash-prefix image for the owner's chip key. The tool deliberately
refuses raw emulator XIP and payloads that do not include the 16 KiB package
boot-area stand-in required by the .fwsc envelope.
"""
from __future__ import annotations
import argparse, hashlib, json, struct
from pathlib import Path

BLOCK=0x30; KEEP=0x2F; BOOT=0x4000; SECTOR=0x1000

def crc16(data: bytes)->int:
    crc=0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc=((crc<<1)^0x1021)&0xffff if crc&0x8000 else (crc<<1)&0xffff
    return crc

def enc(data: bytes, key=0xffff)->bytes:
    # JieLi ENC, pinned to M-Flasher 0.12.1 src/formats.rs.
    # Involutive because the key stream depends only on the evolving key.
    out=bytearray()
    for b in data:
        out.append(b ^ (key & 0xff))
        key=((key << 1) ^ (0x1021 if key & 0x8000 else 0)) & 0xffff
    return bytes(out)

def sfc_crypt_area(data: bytes, key: int, base_off: int = 0) -> bytes:
    """JieLi SFC cipher for app-area bytes, matching M-Flasher app_read.

    Operates in 32-byte blocks. The per-block ENC key is chip_key XOR
    ((app_offset >> 2) & 0xffff). ENC is symmetric, so this encrypts plaintext
    target bytes and decrypts stored flash bytes.
    """
    if not (0 <= key <= 0xffff): raise ValueError("chip key must be 16-bit")
    if base_off % 32 or len(data) % 32: raise ValueError("SFC area must be 32-byte aligned")
    out=bytearray()
    for rel in range(0,len(data),32):
        off=base_off+rel
        out += enc(data[rel:rel+32], key ^ ((off >> 2) & 0xffff))
    return bytes(out)

def chip_key_from_backup_json(path: str) -> int:
    meta=json.loads(Path(path).read_text())
    raw=meta.get("chip key")
    if not isinstance(raw,str) or not raw.startswith("0x"):
        raise ValueError("M-Flasher backup metadata has no chip key")
    key=int(raw,16)
    if not (0 <= key <= 0xffff): raise ValueError("invalid chip key")
    return key

def package(identity:str, flash:bytes)->bytes:
    if not identity.startswith(("FM-1_","MiniFM_")): raise ValueError("identity must target FM-1/MiniFM")
    if len(identity)>20: raise ValueError("identity exceeds fwsc woven identity limit")
    if len(flash)<=BOOT or len(flash)%SECTOR: raise ValueError("flash.bin must exceed boot area and be 4 KiB aligned")
    entry=bytearray(0x50)
    struct.pack_into("<H",entry,4,crc16(flash))
    list_end=0x40+0x50
    struct.pack_into("<II",entry,8,list_end,len(flash))
    entry[0x40:0x49]=b"flash.bin"
    listing=enc(bytes(entry))
    head=bytearray(0x40)
    struct.pack_into("<H",head,2,crc16(listing)); struct.pack_into("<H",head,8,1)
    struct.pack_into("<H",head,0,crc16(head[2:]))
    image=enc(bytes(head))+listing+flash
    raw=bytearray()
    for i in range(20):
        raw += image[i*47:(i+1)*47]
        raw.append((identity.encode()[i]+i+1)&255 if i<len(identity) else 0x7d)
    raw += image[20*47:]
    return bytes(raw)

def parse(raw:bytes):
    if len(raw)<0x1000: raise ValueError("too short")
    n=0
    while n<20 or raw[n*BLOCK+KEEP]==0x7d:
        n+=1
        if (n+1)*BLOCK>len(raw): raise ValueError("bad woven identity")
    ident=""
    for i in range(n):
        m=raw[i*BLOCK+KEEP]
        if m==0x7d: break
        ident += chr((m-i-1)&255)
    image=b"".join(raw[i*BLOCK:i*BLOCK+KEEP] for i in range(n))+raw[n*BLOCK:]
    head=enc(image[:0x40])
    if crc16(head[2:])!=struct.unpack_from("<H",head,0)[0]: raise ValueError("header CRC")
    count=struct.unpack_from("<H",head,8)[0]
    listing=image[0x40:0x40+0x50*count]
    if crc16(listing)!=struct.unpack_from("<H",head,2)[0]: raise ValueError("list CRC")
    found=None
    for i in range(count):
        e=enc(listing[i*0x50:(i+1)*0x50])
        typ,dcrc=struct.unpack_from("<HH",e,0); off,size=struct.unpack_from("<II",e,8)
        name=e[0x40:].split(b"\0",1)[0].decode()
        if off+size>len(image): raise ValueError("file outside image")
        data=image[off:off+size]
        if name=="flash.bin" and typ==0:
            if crc16(data)!=dcrc: raise ValueError("flash CRC")
            found=data
    if found is None: raise ValueError("no flash.bin")
    return ident,found

def main():
    ap=argparse.ArgumentParser()
    sub=ap.add_subparsers(dest="cmd",required=True)
    b=sub.add_parser("build"); b.add_argument("flash"); b.add_argument("out"); b.add_argument("--identity",default="FM-1_GRIMOIRE-P0")
    v=sub.add_parser("verify"); v.add_argument("package")
    a=ap.parse_args()
    if a.cmd=="build":
        flash=Path(a.flash).read_bytes(); raw=package(a.identity,flash); Path(a.out).write_bytes(raw)
        ident,again=parse(raw); assert again==flash
        manifest={"identity":ident,"source_flash":str(a.flash),"flash_bytes":len(flash),"flash_sha256":hashlib.sha256(flash).hexdigest(),"package_bytes":len(raw),"package_sha256":hashlib.sha256(raw).hexdigest(),"warning":"Packaging only: chip-key compatibility must be checked by M-Flasher against the physical unit."}
        Path(a.out+".json").write_text(json.dumps(manifest,indent=2)+"\n")
        print(json.dumps(manifest,indent=2))
    else:
        raw=Path(a.package).read_bytes(); ident,flash=parse(raw)
        print(json.dumps({"identity":ident,"flash_bytes":len(flash),"flash_sha256":hashlib.sha256(flash).hexdigest(),"package_sha256":hashlib.sha256(raw).hexdigest()},indent=2))
if __name__=="__main__": main()
