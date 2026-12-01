#!/usr/bin/env python3
"""Pinned inputs for the private FM-1 owner-assessment build."""
import hashlib, importlib.util, json, re, shutil, struct, subprocess, sys, time, urllib.request
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
DINGHY = "92f17b28f2d05f2f78fd1b160b58475d518902c8"
MFLASHER = "8fbece7348d758ac284325eed455781675ac95ff"
EMU = "736aded65c8e2e9d652cf595fca248734483a877"
TC_SHA = "cb896562418a2be93edb9bac26af4bc81a106a32974002a78e6b9fc203c93990"
TC_URL = "https://github.com/jvitkauskas/pi32v2-llvm/releases/download/pi32v2-23.1.5-2/pi32v2-llvm-23.1.5-2-linux-x64.tar.xz"
SDK_TAG = "AC79NN_SDK_V1.2.1_2023-12-13"
SDK_URL = "https://github.com/amitv87/fw-AC79_AIoT_SDK.git"
SDK_REV = "d179b4484759423312073f5fbb232501aa491047"
SDK_FILES = {
 "uboot.boot": "4e3b4c220dc96641cb5a723f41e68ce41d5261ae9434bb33fbd7f2c59976ded4",
 "cfg_tool.bin": "276579954f076886a6a7694f65dc71c034a63a2c204b76749065c0ac7b010d1b",
 "cfg/eq_cfg_hw.bin": "41167491bffed4651750719c973d2758adeb9021a5670d02d6a53c85ed80ea7d",
}
CANDIDATES = {
 "reference": ("00-Reference", "R", "platform/assessment/reference_app.c", None, None),
 "grimoire": ("01-Grimoire", "G", "platform/emulator/grimoire_app.c", "grimoire", "orbit.c"),
 "chronomorph": ("02-Chronomorph", "C", "platform/emulator/chrono_app.c", "chronomorph", "chrono.c"),
 "ecophon": ("03-Ecophon", "E", "platform/emulator/ecophon_app.c", "ecophon", "ecophon.c"),
}
def digest(path):
 return hashlib.sha256(Path(path).read_bytes()).hexdigest()
def run(args, cwd=None, timeout=240, log=None):
 args = [str(x) for x in args]
 print("+ " + " ".join(args), flush=True)
 p = subprocess.run(args, cwd=cwd, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout)
 if log: Path(log).write_text(p.stdout)
 print(p.stdout, end="", flush=True)
 if p.returncode: raise RuntimeError(f"command failed ({p.returncode}): {args[0]}")
 return p.stdout
def checkout(url, ref, path):
 path = Path(path)
 if not (path / ".git").exists():
  path.mkdir(parents=True, exist_ok=True)
  run(["git", "init", "-q", path])
  run(["git", "-C", path, "remote", "add", "origin", url])
  run(["git", "-C", path, "fetch", "--depth=1", "origin", ref], timeout=900)
  run(["git", "-C", path, "checkout", "--detach", "FETCH_HEAD"])
 head = run(["git", "-C", path, "rev-parse", "HEAD"]).strip()
 if re.fullmatch(r"[0-9a-f]{40}", ref) and head != ref: raise RuntimeError("dependency source pin mismatch")
 return head
def load_module(name, path):
 spec = importlib.util.spec_from_file_location(name, path)
 module = importlib.util.module_from_spec(spec)
 sys.modules[name] = module
 spec.loader.exec_module(module)
 return module
def bootstrap(deps):
 deps.mkdir(parents=True, exist_ok=True)
 checkout("https://github.com/zvenson/dinghy.git", DINGHY, deps / "dinghy")
 checkout("https://github.com/jvitkauskas/m-flasher.git", MFLASHER, deps / "m-flasher")
 archive = deps / "pi32v2.tar.xz"
 if not archive.exists() or digest(archive) != TC_SHA:
  req = urllib.request.Request(TC_URL, headers={"User-Agent": "FM1-owner-assessment"})
  with urllib.request.urlopen(req, timeout=180) as response, archive.open("wb") as out: shutil.copyfileobj(response, out)
 if digest(archive) != TC_SHA: raise RuntimeError("toolchain checksum mismatch")
 tc = deps / "toolchain"
 if not (tc / "bin/clang").exists():
  tc.mkdir(exist_ok=True)
  run(["tar", "-xJf", archive, "-C", tc, "--strip-components=1"])
 sdk = deps / "sdk"
 for attempt in range(3):
  try:
   sdk_revision = checkout(SDK_URL, SDK_REV, sdk)
   break
  except (RuntimeError, subprocess.TimeoutExpired):
   if attempt == 2: raise
   shutil.rmtree(sdk, ignore_errors=True)
   time.sleep(5)
 for rel, expected in SDK_FILES.items():
  if digest(sdk / "cpu/wl82/tools" / rel) != expected: raise RuntimeError("SDK byte mismatch: " + rel)
 if not (sdk / "LICENSE").is_file(): raise RuntimeError("SDK license missing")
 return tc / "bin", sdk, sdk_revision
def ram_load_image(blob, base, maximum):
 # Match pinned Dinghy: only .text goes into OTA, not LLD's ELF-header PT_LOAD.
 if blob[:7] != b"\x7fELF\x01\x01\x01" or len(blob)<52: raise RuntimeError("loader is not ELF32")
 if struct.unpack_from("<H",blob,18)[0]!=241 or struct.unpack_from("<I",blob,24)[0]!=base:
  raise RuntimeError("loader machine/entry")
 shoff=struct.unpack_from("<I",blob,32)[0]
 entsize,count,names_index=struct.unpack_from("<HHH",blob,46)
 if entsize!=40 or not 0<names_index<count or shoff+count*40>len(blob): raise RuntimeError("loader sections")
 sections=[struct.unpack_from("<10I",blob,shoff+i*40) for i in range(count)]
 strings=sections[names_index]
 if strings[4]+strings[5]>len(blob): raise RuntimeError("loader section strings")
 names=blob[strings[4]:strings[4]+strings[5]]
 image=None
 for section in sections:
  name,typ,flags,addr,offset,size,link,info,align,entrysize=section
  label=names[name:].split(b"\0",1)[0] if name<len(names) else b""
  if not flags&2 or not size: continue
  if not base<=addr<addr+size<=base+maximum: raise RuntimeError("allocated loader section outside RAM")
  if typ==8: continue
  if label!=b".text" or typ!=1 or addr!=base or offset+size>len(blob) or image is not None:
   raise RuntimeError("unexpected initialized loader section")
  image=blob[offset:offset+size]
 if not image: raise RuntimeError("empty loader .text")
 return image
def copy_source(root, dest):
 shutil.copytree(root, dest, ignore=shutil.ignore_patterns(".git", "__pycache__", "build", "logo.png", "logo.svg"))
