#!/usr/bin/env python3
"""Build complete, source-bound FM-1 assessment packages; never flash a device."""
import argparse, hashlib, json, re, shutil, sys
from pathlib import Path
from dependencies import ROOT, DINGHY, MFLASHER, TC_SHA, SDK_TAG, SDK_FILES
from renaissance_specs import CANDIDATES
from dependencies import run, digest, bootstrap, copy_source, load_module, ram_load_image

def build_loader(tc, source, out):
 obj = out / "loader"
 obj.mkdir(parents=True)
 cc = [tc / "clang", "-target", "pi32v2", "-mcpu=ac791n"]
 flags = ["-Os", "-ffunction-sections", "-fno-builtin", "-Wall", "-Wno-unused-function",
          "-Ifirmware/hal", "-Ifirmware/src", '-DLDR_NAME="VIBEWARE"', "-DLDR_COLOUR=0x7befu"]
 run(cc + ["-c", source / "firmware/loader/crt0_ldr.S", "-o", obj / "crt0.o"], cwd=source)
 run(cc + flags + ["-c", source / "firmware/loader/loader.c", "-o", obj / "loader.o"], cwd=source)
 elf = obj / "loader.elf"
 run([tc / "ld.lld", "--gc-sections", "-e", "_start", "-T", source / "firmware/loader/loader.ld",
      obj / "crt0.o", obj / "loader.o", "-o", elf], cwd=source)
 if run([tc / "llvm-nm", "-u", elf]).strip(): raise RuntimeError("unresolved loader symbols")
 run([tc / "llvm-readelf", "-h", "-l", "-S", elf], log=obj / "loader-elf.txt")
 image = ram_load_image(elf.read_bytes(), 0x01C0A800, 0x14000)
 sys.path.insert(0, str(source / "tools"))
 buildmod = load_module("dinghy_build", source / "tools/build.py")
 ota = buildmod.ldr_wrap(image)
 (obj / "ota.bin").write_bytes(ota)
 return ota

def build_one(name, tc, sdk, source, ota, out, revision, sdk_revision, deps):
 label, code, kind, sources = CANDIDATES[name]
 dest = out / name
 dest.mkdir(parents=True)
 here = ROOT / "platform/emulator"
 engine = ROOT / "platform/renaissance"
 product, version = f"FM-1_{code}{revision[:8]}", "R2-" + revision[:8]
 cc = [tc / "clang", "-target", "pi32v2", "-mcpu=ac791n"]
 flags = ["-Os", "-ffunction-sections", "-fno-builtin", "-Wall", "-Wno-unused-function",
          "-Ifirmware/hal", "-Ifirmware/src", "-Ifirmware/gen", f"-I{engine}", f"-I{here}",
          f"-I{here / 'include'}", "-DVIBEWARE_MFLASHER_ONLY=1", f"-DREN_KIND={kind}",
          f'-DAPP_VER="{version}"', f'-DFELUCCA_ID="{product}"']
 run(cc + flags + ["-c", engine / "app.c", "-o", dest / "app.o"],
     cwd=source, log=dest / "compile-app.log")
 objects = [dest / "app.o"]
 for index, core_name in enumerate(sources):
  core = dest / f"core-{index}.o"
  run(cc + ["-Os", "-ffreestanding", "-fno-builtin", "-ffunction-sections",
            f"-I{here / 'include'}", "-Wall", "-Wextra", "-Werror",
            "-c", ROOT / "instruments" / core_name, "-o", core],
      cwd=source, log=dest / f"compile-core-{index}.log")
  objects.append(core)
 for rel in ("crt0.S", "hal/fm1_vec.S", "hal/fm1_isr.S"):
  obj = dest / (Path(rel).stem + ".o")
  run(cc + ["-c", source / "firmware" / rel, "-o", obj], cwd=source)
  objects.insert(0, obj)
 elf = dest / (name + ".elf")
 run([tc / "ld.lld", "--gc-sections", "-e", "_start", "-T", source / "firmware/app.ld",
      "-Map=" + str(dest / "application.map"), *objects, "-o", elf], cwd=source, log=dest / "link.log")
 if run([tc / "llvm-nm", "-u", elf], log=dest / "undefined.txt").strip(): raise RuntimeError("unresolved app symbols")
 symbols = run([tc / "llvm-nm", "-n", elf], log=dest / "symbols.txt")
 run([tc / "llvm-readelf", "-h", "-l", elf], log=dest / "elf.txt")
 run([tc / "llvm-size", "-A", elf], log=dest / "size.txt")
 table = {p[-1]: int(p[0], 16) for line in symbols.splitlines()
          if len(p := line.split()) >= 3 and re.fullmatch("[0-9a-fA-F]+", p[0])}
 ram, pool = table["_bss_end"] - 0x01C08000, table["_pool_end"] - 0x01C20000
 if not 0 <= ram <= 96*1024 or not 0 <= pool <= 0x54000 or table["_start"] != 0x02000120:
  raise RuntimeError("target memory/entry contract failed")
 converter = load_module("assessment_elf_xip", here / "elf_xip.py")
 xip, segments = converter.flatten(elf.read_bytes())
 if xip[:0x120] != b"\xff"*0x120 or xip[0x120:0x124] != bytes.fromhex("04818000"):
  raise RuntimeError("production entry stub/padding invalid")
 app = xip[0x120:]
 app += b"\xff" * (-len(app) % 4)
 if len(app) > 0x8DFBC: raise RuntimeError("app exceeds FM-1 slot")
 app_path = dest / (name + ".app.bin")
 app_path.write_bytes(app)
 (dest / (name + ".xip.bin")).write_bytes(b"\xff"*0x120 + app)
 sys.path.insert(0, str(source / "tools"))
 packer = load_module("fm1pkg_make", source / "tools/fm1pkg_make.py")
 packer.set_board("fm1")
 packer.SDK = sdk
 flash = packer.flash_image(app, 0x980F)
 filename = f"{label}.fwsc"
 pkg = dest / filename
 pkg.write_bytes(packer.ufw(flash, ota, product))
 run([sys.executable, ROOT / "delivery/assessment/verify_package.py", pkg, "--key", "0x980f",
      "--identity", product, "--app-image", app_path, "--mflasher-source", deps / "m-flasher"],
     log=dest / "package-verification.json")
 manifest = {
  "instrument": name, "purpose": "Renaissance second-generation owner-assessment candidate",
  "engine_kind": kind, "engine_sources": {p: digest(ROOT / "instruments" / p) for p in sources},
  "runtime_patch_sha256": digest(ROOT / "platform/assessment/runtime.patch"),
  "panel_adapter_sha256": digest(engine / "app.c"),
  "source_commit": revision, "source_tree": run(["git", "-C", ROOT, "rev-parse", "HEAD^{tree}"]).strip(),
  "filename": filename, "identity": product, "version": version, "package_sha256": digest(pkg),
  "app_sha256": hashlib.sha256(app).hexdigest(), "elf_sha256": digest(elf),
  "app_bytes": len(app), "ram_data_bss_bytes": ram, "pool_bytes": pool,
  "target": "FM-1 / AC791N / pi32v2; 1 MiB flash", "sample_rate_hz": 44100,
  "standard_chip_key": "0x980F; M-Flasher must refuse a connected-unit mismatch",
  "compiler_archive_sha256": TC_SHA, "dinghy_commit": DINGHY, "mflasher_commit": MFLASHER,
  "sdk_tag": SDK_TAG, "sdk_commit": sdk_revision, "sdk_files_sha256": SDK_FILES,
  "build_flags": flags, "entry": "0x02000120", "package_flash_prefix_bytes": len(flash),
  "mflasher_install_start": "0x4000", "mflasher_install_end_exclusive": "0x93000",
  "bootloader": "preserved by M-Flasher Install firmware",
  "persistence": "RAM only; legacy OTA disabled in assessment runtime",
  "target_build": "PASS", "package_checks": "PASS", "virtual_target": "NOT RUN by build.py",
  "physical_boot_audio_controls_timing": "NOT RUN; owner hardware required",
 }
 (dest / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
 return manifest

def main():
 p = argparse.ArgumentParser()
 p.add_argument("--deps", type=Path, required=True)
 p.add_argument("--output", type=Path, required=True)
 p.add_argument("--candidates", nargs="+", choices=CANDIDATES, default=list(CANDIDATES))
 a = p.parse_args()
 deps, out = a.deps.resolve(), a.output.resolve()
 if run(["git", "-C", ROOT, "status", "--porcelain", "--untracked-files=no"]).strip():
  raise RuntimeError("tracked source is dirty")
 revision = run(["git", "-C", ROOT, "rev-parse", "HEAD"]).strip()
 out.mkdir(parents=True, exist_ok=True)
 tc, sdk, sdk_revision = bootstrap(deps)
 run([sys.executable, ROOT / "delivery/assessment/bundle.py", "stage", "--build", out, "--deps", deps])
 source = deps / "dinghy-assessment"
 if source.exists(): shutil.rmtree(source)
 run(["git", "clone", "--no-hardlinks", deps / "dinghy", source])
 run(["git", "apply", "--check", ROOT / "platform/assessment/runtime.patch"], cwd=source)
 run(["git", "apply", ROOT / "platform/assessment/runtime.patch"], cwd=source)
 for cc in ("gcc", "clang"):
  run([sys.executable, ROOT / "platform/assessment/test_runtime_patch.py", source, "--cc", cc],
      log=out / ("hardware-runtime-" + cc + ".txt"))
 ota = build_loader(tc, source, out)
 manifests, failures = [], {}
 for name in a.candidates:
  try: manifests.append(build_one(name, tc, sdk, source, ota, out, revision, sdk_revision, deps))
  except Exception as exc:
   failures[name] = str(exc)
   print(f"FAILED {name}: {exc}", flush=True)
 (out / "build-summary.json").write_text(json.dumps(
  {"source_commit": revision, "candidates": manifests, "failures": failures}, indent=2) + "\n")
 if failures: raise SystemExit("candidate build failure; no owner bundle assembled")
if __name__ == "__main__": main()
