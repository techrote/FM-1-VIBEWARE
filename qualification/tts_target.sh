#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
HERE="$ROOT/qualification"
PLATFORM="$ROOT/platform/emulator"
DINGHY=92f17b28f2d05f2f78fd1b160b58475d518902c8
EMU=736aded65c8e2e9d652cf595fca248734483a877
CYDAUX="${CYDAUX_REF:-da4af8cd782eac347b405179eff280a7982d3be0}"
[[ "$CYDAUX" =~ ^[0-9a-f]{40}$ ]] || { echo 'FAIL: CYDAUX_REF must be an exact SHA' >&2; exit 1; }
# The runner compiles live checkout files; HEAD alone is not their identity.
# Scope includes source/header search roots and qualification scripts. Results
# are outside these roots, so a retry may retain prior evidence until validated.
CANDIDATE="$(git -C "$ROOT" rev-parse --verify HEAD)"
CANDIDATE_TREE="$(git -C "$ROOT" rev-parse 'HEAD^{tree}')"
verify_source(){
  local status
  if [[ "$(git -C "$ROOT" rev-parse --verify HEAD)" != "$CANDIDATE" ||
        "$(git -C "$ROOT" rev-parse 'HEAD^{tree}')" != "$CANDIDATE_TREE" ]]; then
    echo 'FAIL: candidate HEAD/tree changed during target qualification' >&2; return 1
  fi
  status="$(git -C "$ROOT" status --porcelain=v1 --untracked-files=all --ignored=matching -- qualification platform/companion platform/emulator instruments/voxform instruments/glossolalia)" || return 1
  if [[ -n "$status" ]]; then
    printf 'FAIL: target inputs differ from committed source:\n%s\n' "$status" >&2; return 1
  fi
  # Git status can hide raw input changes via index flags, filemode or filters.
  # Check actual regular-file bytes and executable modes against the pinned tree.
  python3 - "$ROOT" "$CANDIDATE_TREE" <<'PY_SOURCE' || return 1
import hashlib, os, stat, subprocess, sys
root, tree = sys.argv[1:]
roots = ['qualification', 'platform/companion', 'platform/emulator',
         'instruments/voxform', 'instruments/glossolalia']
def git(*args):
    return subprocess.check_output(['git', '-C', root, *args])
for record in git('ls-files', '-v', '-z', '--', *roots).split(b'\0'):
    if record and record[:2] != b'H ':
        sys.exit('FAIL: nonordinary target index entry: ' + repr(record))
for record in git('ls-tree', '-r', '-z', tree, '--', *roots).split(b'\0'):
    if not record:
        continue
    meta, name = record.split(b'\t', 1)
    mode, kind, oid = meta.split()
    path = os.path.join(os.fsencode(root), name)
    # The target runner's scoped inputs must be regular source files.
    if kind != b'blob' or mode not in (b'100644', b'100755'):
        sys.exit('FAIL: unsupported target input type: ' + repr(name))
    st = os.lstat(path)
    if not stat.S_ISREG(st.st_mode) or bool(st.st_mode & stat.S_IXUSR) != (mode == b'100755'):
        sys.exit('FAIL: target input mode/type mismatch: ' + repr(name))
    with open(path, 'rb') as f:
        data = f.read()
    got = hashlib.sha1(b'blob ' + str(len(data)).encode() + b'\0' + data).hexdigest().encode()
    if got != oid:
        sys.exit('FAIL: target input raw blob mismatch: ' + repr(name))
PY_SOURCE
}
verify_source
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
RES="$ROOT/tts-target-results"
rm -rf "$RES"; mkdir "$RES"
TC_SHA=cb896562418a2be93edb9bac26af4bc81a106a32974002a78e6b9fc203c93990
checkout(){ git init -q "$2"; git -C "$2" remote add origin "$1"; git -C "$2" fetch --depth=1 origin "$3"; git -C "$2" checkout --detach FETCH_HEAD; test "$(git -C "$2" rev-parse HEAD)" = "$3"; }
checkout https://github.com/zvenson/dinghy.git "$TMP/dinghy" "$DINGHY"
checkout https://github.com/joakimeriksson/fm1-emu.git "$TMP/emu" "$EMU"
checkout https://github.com/techrote/FM-1-CYDaux.git "$TMP/cydaux" "$CYDAUX"
curl -fL --retry 2 --max-time 180 -o "$TMP/tc.tar.xz" https://github.com/jvitkauskas/pi32v2-llvm/releases/download/pi32v2-23.1.5-2/pi32v2-llvm-23.1.5-2-linux-x64.tar.xz
printf '%s  %s\n' "$TC_SHA" "$TMP/tc.tar.xz" | sha256sum -c -
mkdir "$TMP/tc"; tar -xJf "$TMP/tc.tar.xz" -C "$TMP/tc" --strip-components=1; TC="$TMP/tc/bin"
printf 'candidate=%s\nintegration_base=990ffd8cc8ee819c5477367e3f683f03e2e288db\ntts_checkpoint=0b81b66530a9b1af496ec54e2187cc5b6b0cc1a6\ncydaux=%s\ndinghy=%s\nemu=%s\ntoolchain=%s\n' "$CANDIDATE" "$CYDAUX" "$DINGHY" "$EMU" "$TC_SHA" > "$RES/pins.txt"
printf 'candidate_tree=%s\ncydaux_tree=%s\n' "$CANDIDATE_TREE" "$(git -C "$TMP/cydaux" rev-parse 'HEAD^{tree}')" >> "$RES/pins.txt"
"$TC/clang" --version > "$RES/compiler.txt"

gcc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -I"$ROOT/platform/companion" -c "$ROOT/platform/companion/cyd_endpoint.c" -o "$TMP/cyd-endpoint-host.o"
g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic \
  -I"$TMP/cydaux/include" -I"$ROOT/platform/companion" \
  "$ROOT/qualification/tts_cydaux_contract.cpp" "$TMP/cydaux/src/companion.cpp" "$TMP/cydaux/src/midi.cpp" "$TMP/cyd-endpoint-host.o" \
  -o "$TMP/tts-cydaux-contract"
"$TMP/tts-cydaux-contract" | tee "$RES/cydaux-contract.txt"

git -C "$TMP/dinghy" archive "$DINGHY" | tar -x -C "$TMP" --transform='s,^,source/,'
SOURCE="$TMP/source"
# Reuse the reviewed PLATFORM companion overlay: Dinghy OTA must leave the
# non-commercial CY1 namespace to companion_service() instead of racing it.
python3 "$ROOT/platform/companion/prepare_platform.py" "$SOURCE"
python3 "$ROOT/platform/companion/prepare_config_epoch.py" "$SOURCE"
python3 "$ROOT/platform/companion/prepare_ota_epoch.py" "$SOURCE"
python3 "$ROOT/platform/companion/prepare_legacy_rx_epoch.py" "$SOURCE"

build(){
  local name="$1" app="$2"
  cp "$app" "$SOURCE/firmware/src/dinghy.c"
  "$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffunction-sections -fno-builtin -Wall -Wno-unused-function -I"$SOURCE/firmware/hal" -I"$SOURCE/firmware/src" -I"$SOURCE/firmware/gen" -I"$ROOT/instruments/voxform" -I"$ROOT/instruments/glossolalia" -I"$ROOT/platform/companion" -I"$PLATFORM" -DAPP_VER='"dev"' -DFELUCCA_ID='"FM-1_990"' -c "$SOURCE/firmware/src/dinghy.c" -o "$TMP/$name-app.o"
  "$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffreestanding -fno-builtin -ffunction-sections -I"$PLATFORM/include" -I"$ROOT/instruments/voxform" -Wall -Wextra -Werror -c "$ROOT/instruments/voxform/voxform.c" -o "$TMP/$name-voice.o"
  "$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffreestanding -fno-builtin -ffunction-sections -I"$ROOT/platform/companion" -Wall -Wextra -Werror -c "$ROOT/platform/companion/cyd_endpoint.c" -o "$TMP/$name-cyd.o"
  local extra=()
  if [ "$name" = glossolalia ]; then
    "$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffreestanding -fno-builtin -ffunction-sections -I"$ROOT/instruments/voxform" -I"$ROOT/instruments/glossolalia" -Wall -Wextra -Werror -c "$ROOT/instruments/glossolalia/gloss.c" -o "$TMP/$name-gloss.o"
    extra+=("$TMP/$name-gloss.o")
  fi
  for src in firmware/crt0.S firmware/hal/fm1_vec.S firmware/hal/fm1_isr.S; do "$TC/clang" -target pi32v2 -mcpu=ac791n -c "$SOURCE/$src" -o "$TMP/$(basename "$src" .S)-$name.o"; done
  "$TC/ld.lld" --gc-sections -e _start -T "$SOURCE/firmware/app.ld" -Map="$RES/$name.map" "$TMP/crt0-$name.o" "$TMP/fm1_vec-$name.o" "$TMP/fm1_isr-$name.o" "$TMP/$name-app.o" "$TMP/$name-voice.o" "$TMP/$name-cyd.o" "${extra[@]}" -o "$TMP/$name.elf"
  test -z "$("$TC/llvm-nm" -u "$TMP/$name.elf")"
  "$TC/llvm-size" -A "$TMP/$name.elf" > "$RES/$name-size.txt"
  "$TC/llvm-readelf" -h -l "$TMP/$name.elf" > "$RES/$name-elf.txt"
  "$TC/llvm-nm" "$TMP/$name.elf" > "$RES/$name-symbols.txt"
  awk '/ target_audio_blocks$| target_audio_max_ticks$| target_reply_deferrals$| event_overflow$/ {print $3" "$1}' "$RES/$name-symbols.txt" > "$TMP/$name-metrics.txt"
  test "$(wc -l < "$TMP/$name-metrics.txt")" = 4
  python3 "$PLATFORM/elf_xip.py" "$TMP/$name.elf" "$TMP/$name.xip.bin" > "$RES/$name-xip.json"
  cp "$TMP/$name.elf" "$RES/$name-target.elf"
  cp "$TMP/$name.xip.bin" "$RES/$name-emulator.xip.bin"
}
build voxform "$ROOT/instruments/voxform/fm1_app.c"
build glossolalia "$ROOT/instruments/glossolalia/fm1_app.c"
cat > "$RES/TARGET-ARTIFACTS.txt" <<'EOF'
The *.xip.bin files are raw emulator XIP evaluators produced by the pinned PLATFORM route.
Per docs/ARCHITECTURE.md, raw emulator XIP is not a flashable FM-1 firmware package.
The *.elf files are qualification/link artifacts. No physical flashing is authorized by this PR.
EOF

rustup toolchain install 1.95.0 --profile minimal
rustup run 1.95.0 cargo build --release --locked -p fm1-emu --manifest-path "$TMP/emu/Cargo.toml"
EXE="$TMP/emu/target/release/fm1-emu"
mkdir -p "$TMP/tts-usb/src"
cp "$ROOT/qualification/tts_usb_harness.rs" "$TMP/tts-usb/src/main.rs"
cat > "$TMP/tts-usb/Cargo.toml" <<EOF
[package]
name = "tts-usb-qualification"
version = "0.1.0"
edition = "2021"
[dependencies]
fm1-soc = { path = "$TMP/emu/crates/fm1-soc" }
fm1-core = { path = "$TMP/emu/crates/fm1-core" }
[profile.release]
opt-level = 3
EOF
rustup run 1.95.0 cargo build --release --offline --manifest-path "$TMP/tts-usb/Cargo.toml"
USB_EXE="$TMP/tts-usb/target/release/tts-usb-qualification"
for name in voxform glossolalia; do
  timeout 900 "$USB_EXE" "$name" "$TMP/$name.xip.bin" "$RES/$name-usb" "$TMP/$name-metrics.txt" instruction | tee "$RES/$name-usb.log"
done
run_case(){ local name="$1" image="$2" keys="$3"; local d="$TMP/run-$name"; mkdir "$d"; (cd "$d"; FM1_LCD_TIMED=1 timeout 300 "$EXE" --bin "$image" --entry 0x02000120 --ms 4500 --keys "$keys" --flash-chip p25q80 --wav "$RES/$name.wav" --quiet) > "$RES/$name.log" 2>&1; }
run_case voxform "$TMP/voxform.xip.bin" '600-650:N3,600-650:N4,760-810:N5,900:midi:904064,1300-1350:PLAY,2600-2650:HOME,2900-2950:N6,3900-3950:HOME'
run_case voxform-repeat "$TMP/voxform.xip.bin" '600-650:N3,600-650:N4,760-810:N5,900:midi:904064,1300-1350:PLAY,2600-2650:HOME,2900-2950:N6,3900-3950:HOME'
run_case glossolalia "$TMP/glossolalia.xip.bin" '600-650:N8,600-650:N9,900:midi:904364,1500-1550:GLO,1700-1750:PLAY,2600-2650:HOME,2900-2950:N10,3900-3950:HOME'
run_case glossolalia-repeat "$TMP/glossolalia.xip.bin" '600-650:N8,600-650:N9,900:midi:904364,1500-1550:GLO,1700-1750:PLAY,2600-2650:HOME,2900-2950:N10,3900-3950:HOME'
cmp "$RES/voxform.wav" "$RES/voxform-repeat.wav"
cmp "$RES/glossolalia.wav" "$RES/glossolalia-repeat.wav"
if cmp -s "$RES/voxform.wav" "$RES/glossolalia.wav"; then echo 'FAIL: target instruments aliased' >&2; exit 1; fi
python3 "$HERE/analyze_tts_target.py" "$RES/voxform.wav" "$RES/glossolalia.wav" > "$RES/audio.json"
verify_source
echo 'VOXFORM + GLOSSOLALIA target build/emulator deterministic PCM/HOME PASS' | tee "$RES/result.txt"
