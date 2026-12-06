#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
HERE="$ROOT/qualification"
PLATFORM="$ROOT/platform/emulator"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
RES="$ROOT/tts-population-target-results"
rm -rf "$RES"; mkdir "$RES"
DINGHY=92f17b28f2d05f2f78fd1b160b58475d518902c8
EMU=736aded65c8e2e9d652cf595fca248734483a877
TC_SHA=cb896562418a2be93edb9bac26af4bc81a106a32974002a78e6b9fc203c93990
checkout(){ git init -q "$2"; git -C "$2" remote add origin "$1"; git -C "$2" fetch --depth=1 origin "$3"; git -C "$2" checkout --detach FETCH_HEAD; test "$(git -C "$2" rev-parse HEAD)" = "$3"; }
checkout https://github.com/zvenson/dinghy.git "$TMP/dinghy" "$DINGHY"
checkout https://github.com/joakimeriksson/fm1-emu.git "$TMP/emu" "$EMU"
curl -fL --retry 2 --max-time 180 -o "$TMP/tc.tar.xz" https://github.com/jvitkauskas/pi32v2-llvm/releases/download/pi32v2-23.1.5-2/pi32v2-llvm-23.1.5-2-linux-x64.tar.xz
printf '%s  %s\n' "$TC_SHA" "$TMP/tc.tar.xz" | sha256sum -c -
mkdir "$TMP/tc"; tar -xJf "$TMP/tc.tar.xz" -C "$TMP/tc" --strip-components=1; TC="$TMP/tc/bin"
printf 'candidate=%s\npredecessor=7e72c35cdb1b29268d6873d88e94de25f6f7306e\ndinghy=%s\nemu=%s\ntoolchain=%s\n' "$(git -C "$ROOT" rev-parse HEAD)" "$DINGHY" "$EMU" "$TC_SHA" > "$RES/pins.txt"
"$TC/clang" --version > "$RES/compiler.txt"


git -C "$TMP/dinghy" archive "$DINGHY" | tar -x -C "$TMP" --transform='s,^,source/,'
SOURCE="$TMP/source"
# Only standalone paths in this stage; no common endpoint replacement.
build(){
  local instrument="$1" variant="${2:-}" name="$1${2:-}"
  local extra=() endpoint=()
  if [ "$variant" = -companion ]; then
    extra+=(-DPOP_TYPED_USB_CANDIDATE)
    "$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffreestanding -fno-builtin -ffunction-sections -I"$ROOT/platform/companion" -Wall -Wextra -Werror -c "$ROOT/platform/companion/cyd_endpoint.c" -o "$TMP/$name-cyd.o"
    endpoint+=("$TMP/$name-cyd.o")
  fi
  cp "$ROOT/instruments/$instrument/fm1_app.c" "$SOURCE/firmware/src/dinghy.c"
  # Resolve original relative include through instrument-specific include path.
  "$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffunction-sections -fno-builtin -Wall -Wno-unused-function -I"$SOURCE/firmware/hal" -I"$SOURCE/firmware/src" -I"$SOURCE/firmware/gen" -I"$ROOT/instruments/$instrument" -I"$ROOT/instruments/tts_population" -I"$ROOT/platform/companion" -I"$PLATFORM" "${extra[@]}" -DAPP_VER='"dev"' -DFELUCCA_ID='"FM-1_990"' -c "$SOURCE/firmware/src/dinghy.c" -o "$TMP/$name-app.o"
  for src in instruments/voxform/voxform.c instruments/tts_population/population.c; do
    "$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffreestanding -fno-builtin -ffunction-sections -I"$PLATFORM/include" -Wall -Wextra -Werror -c "$ROOT/$src" -o "$TMP/$name-$(basename "$src" .c).o"
  done
  for src in firmware/crt0.S firmware/hal/fm1_vec.S firmware/hal/fm1_isr.S; do "$TC/clang" -target pi32v2 -mcpu=ac791n -c "$SOURCE/$src" -o "$TMP/$(basename "$src" .S)-$name.o"; done
  "$TC/ld.lld" --gc-sections -e _start -T "$SOURCE/firmware/app.ld" -Map="$RES/$name.map" "$TMP/crt0-$name.o" "$TMP/fm1_vec-$name.o" "$TMP/fm1_isr-$name.o" "$TMP/$name-app.o" "$TMP/$name-voxform.o" "$TMP/$name-population.o" "${endpoint[@]}" -o "$TMP/$name.elf"
  test -z "$("$TC/llvm-nm" -u "$TMP/$name.elf")"
  "$TC/llvm-size" -A "$TMP/$name.elf" > "$RES/$name-size.txt"
  "$TC/llvm-nm" "$TMP/$name.elf" > "$RES/$name-symbols.txt"
  python3 "$PLATFORM/elf_xip.py" "$TMP/$name.elf" "$TMP/$name.xip.bin" > "$RES/$name-xip.json"
  grep -E " (target_audio_blocks|target_audio_max_ticks|applied_event|applied_serial|applied|owner|overflow)$" "$RES/$name-symbols.txt" > "$RES/$name-applied-symbols.txt"
  test "$(wc -l < "$RES/$name-applied-symbols.txt")" -eq 7
  # Presence of coherent audio and separate canonical receipts in the actual target.
  grep -E ' (audio_receipt|audio_generation)$' "$RES/$name-symbols.txt" > "$RES/$name-receipt-symbols.txt"
  test "$(wc -l < "$RES/$name-receipt-symbols.txt")" -eq 2
  if [ "$instrument" = semantic_herald ]; then
    grep -E ' canonical_receipts$' "$RES/$name-symbols.txt" >> "$RES/$name-receipt-symbols.txt"
  fi
  cp "$TMP/$name.elf" "$RES/$name-target.elf"
  cp "$TMP/$name.xip.bin" "$RES/$name-emulator.xip.bin"
}
build chimeravox
build semantic_herald
# Only opt-in candidate images use the reviewed private OTA namespace overlay.
python3 "$ROOT/platform/companion/prepare_platform.py" "$SOURCE"
python3 "$ROOT/platform/companion/prepare_config_epoch.py" "$SOURCE"
python3 "$ROOT/platform/companion/prepare_ota_epoch.py" "$SOURCE"
python3 "$ROOT/platform/companion/prepare_legacy_rx_epoch.py" "$SOURCE"
build chimeravox -companion
build semantic_herald -companion
echo 'Raw XIP is emulator-only, NOT installable FM-1 firmware. No flashing authorized.' > "$RES/TARGET-ARTIFACTS.txt"
rustup toolchain install 1.95.0 --profile minimal
rustup run 1.95.0 cargo build --release --locked -p fm1-emu --manifest-path "$TMP/emu/Cargo.toml"
EXE="$TMP/emu/target/release/fm1-emu"
run_case(){ local name="$1" image="$2" keys="$3"; local d="$TMP/run-$name"; mkdir "$d"; (cd "$d"; FM1_LCD_TIMED=1 timeout 300 "$EXE" --bin "$image" --entry 0x02000120 --ms 4500 --keys "$keys" --flash-chip p25q80 --wav "$RES/$name.wav" --quiet) > "$RES/$name.log" 2>&1; }
for name in chimeravox semantic_herald; do
  keys='600-650:N1,600-650:N2,900:midi:903064,1400-1450:PLAY,2600-2650:HOME,2900-2950:N1,3900-3950:HOME'
  run_case "$name" "$TMP/$name.xip.bin" "$keys"
  run_case "$name-repeat" "$TMP/$name.xip.bin" "$keys"
  cmp "$RES/$name.wav" "$RES/$name-repeat.wav"
done
if cmp -s "$RES/chimeravox.wav" "$RES/semantic_herald.wav"; then echo 'FAIL: instrument audio aliased' >&2; exit 1; fi
python3 "$HERE/analyze_tts_target.py" "$RES/chimeravox.wav" "$RES/semantic_herald.wav" > "$RES/audio.json"
echo 'STANDALONE_POPULATION_TARGET_PASS; no CY1, physical or listener claim' > "$RES/result.txt"

# Candidate typed USB is a separate emulated route, never the standalone default.
mkdir -p "$TMP/population-usb/src"
cp "$HERE/tts_population_usb.rs" "$TMP/population-usb/src/main.rs"
cat > "$TMP/population-usb/Cargo.toml" <<EOF
[package]
name = "population-usb-qualification"
version = "0.1.0"
edition = "2021"
[dependencies]
fm1-soc = { path = "$TMP/emu/crates/fm1-soc" }
fm1-core = { path = "$TMP/emu/crates/fm1-core" }
[profile.release]
opt-level = 3
EOF
rustup run 1.95.0 cargo build --release --offline --manifest-path "$TMP/population-usb/Cargo.toml"
for name in chimeravox semantic_herald; do
  timeout 600 "$TMP/population-usb/target/release/population-usb-qualification" "$name" "$TMP/$name-companion.xip.bin" "$RES/$name-companion" | tee "$RES/$name-companion-usb.log"
done
echo 'CANDIDATE_TYPED_POPULATION_USB_PASS; emulator-only, pending joint registry and independent qualification' > "$RES/candidate-usb-result.txt"
# Resource-specific follow-up, same unmodified production build and pinned emulator.
# Preserve the preceding mandatory functional witnesses. No manual rerun.
for name in chimeravox semantic_herald; do
  timeout 600 "$TMP/population-usb/target/release/population-usb-qualification" "$name" "$TMP/$name-companion.xip.bin" "$RES/$name-companion" --resources "$RES/$name-companion-symbols.txt" | tee "$RES/$name-companion-resource.log"
done
