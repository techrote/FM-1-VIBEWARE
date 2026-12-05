#!/usr/bin/env bash
# Private emulator evidence only; no executable/firmware publication.
set -euo pipefail
export LC_ALL=C
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
HERE="$ROOT/platform/companion"
ENGINE="$ROOT/instruments/ecophon"
PLATFORM="$ROOT/platform/emulator"
TEST="$PLATFORM/tests/eco_cyd_usb"
CYD=62129f8fee0ff215d771a100dd74c1bbf0990ccd
DINGHY=92f17b28f2d05f2f78fd1b160b58475d518902c8
EMU=736aded65c8e2e9d652cf595fca248734483a877
TC_SHA=cb896562418a2be93edb9bac26af4bc81a106a32974002a78e6b9fc203c93990
# Single source for the compiler-checked observer offset and Rust argument.
SESSION_OFFSET=136
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
RES="$ROOT/ecophon-audio-epoch-results"
mkdir -p "$RES"
checkout() {
    git init -q "$2"
    git -C "$2" remote add origin "$1"
    git -C "$2" fetch --depth=1 origin "$3"
    git -C "$2" checkout --detach FETCH_HEAD
    test "$(git -C "$2" rev-parse HEAD)" = "$3"
}
test "$(git -C "$ROOT" rev-parse HEAD^)" = 2a332ef2e5310d68a681dec64a77bf32698201c2
printf 'witness=%s\nproduction=%s\ndinghy=%s\nemulator=%s\ntoolchain=%s\n' "$(git -C "$ROOT" rev-parse HEAD)" "994870a5843e763a15d77f6dce17189e19331bd5" "$DINGHY" "$EMU" "$TC_SHA" > "$RES/pins.txt"
checkout https://github.com/zvenson/dinghy.git "$TMP/dinghy" "$DINGHY"
checkout https://github.com/joakimeriksson/fm1-emu.git "$TMP/emu" "$EMU"
curl -fL --retry 2 --max-time 240 -o "$TMP/tc.tar.xz" https://github.com/jvitkauskas/pi32v2-llvm/releases/download/pi32v2-23.1.5-2/pi32v2-llvm-23.1.5-2-linux-x64.tar.xz
printf '%s  %s\n' "$TC_SHA" "$TMP/tc.tar.xz" | sha256sum -c -
mkdir "$TMP/tc" "$TMP/source"
tar -xJf "$TMP/tc.tar.xz" -C "$TMP/tc" --strip-components=1
TC="$TMP/tc/bin"
"$TC/clang" --version > "$RES/compiler.txt"
git -C "$TMP/dinghy" archive "$DINGHY" | tar -x -C "$TMP/source"
python3 "$HERE/prepare_platform.py" "$TMP/source"
python3 "$HERE/prepare_config_epoch.py" "$TMP/source"
python3 "$HERE/prepare_ota_epoch.py" "$TMP/source"
# Capture relevant exact-source IRQ scheduling excerpts, not a priority inference.
{
    printf '%s\n' 'Dinghy IRQ registration/mask and vector excerpts:'
    grep -nEi 'irq|interrupt|priority|\bcli\b|\bsti\b' "$TMP/source/firmware/hal/fm1_vec.S" "$TMP/source/firmware/hal/fm1_isr.S" "$TMP/source/firmware/src/platform.c" "$TMP/source/firmware/hal/fm1_flash.h" || true
    printf '%s\n' 'Pinned emulator IRQ scheduling excerpts:'
    grep -RInE --include='*.rs' 'fn (.*irq|.*interrupt)|irq_priority|irq_pending|interrupt_mask|interrupt_enabled|pending_irq|irq_mask|global_irq|\bRETI\b' "$TMP/emu/crates/fm1-soc/src" "$TMP/emu/crates/fm1-core/src" || true
} > "$RES/irq-source-excerpts.txt"
# Exact clock/IRQ source evidence for independent scheduling adjudication.
{
  grep -nE 'HALF_FRAMES|HALF_WORDS|fm1_audio_init|fm1_timer5_start' "$TMP/source/firmware/src/platform.c"
  sed -n '525,548p' "$TMP/emu/crates/fm1-core/src/lib.rs"
  sed -n '560,582p' "$TMP/emu/crates/fm1-soc/src/machine.rs"
  sed -n '499,501p;543,545p;641,646p;886,942p' "$TMP/emu/crates/fm1-soc/src/periph.rs"
  grep -nE 'usb_period =|usb_next =' "$TMP/emu/crates/fm1-soc/src/lib.rs"
  grep -nE 'config_probe_frame|config_probe_start|HostState::Configured' "$ROOT/qualification/staged-tx-witness-082/overlay.py"
} > "$RES/frame-scheduling-source.txt"
cp "$PLATFORM/ecophon_app.c" "$TMP/source/firmware/src/dinghy.c"
# Compile-time layout guards; exact XIP hash below also guards generated runtime.
cat >> "$TMP/source/firmware/src/dinghy.c" <<'LAYOUT'
_Static_assert(sizeof(EcoPanelQueue)==148, "queue layout");
_Static_assert(__builtin_offsetof(EcoPanelQueue,receipt_state)==130, "receipt offset");
_Static_assert(__builtin_offsetof(EcoPanelQueue,session)==VW_WITNESS_SESSION_OFFSET, "session offset");
_Static_assert(ECO_RECEIPT_PENDING==1 && ECO_RECEIPT_APPLIED==2 && ECO_RECEIPT_RETIRED==6,"receipt values");
LAYOUT
cd "$TMP/source"
"$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffunction-sections -fno-builtin -Wall -Wno-unused-function \
    -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -I"$ENGINE" -I"$HERE" -I"$PLATFORM" -I"$PLATFORM/include" \
    -DVW_WITNESS_SESSION_OFFSET="$SESSION_OFFSET" -DVIBEWARE_ECOPHON_CYD_CANDIDATE=1 -DAPP_VER='"dev"' -DFELUCCA_ID='"FM-1_990"' -c firmware/src/dinghy.c -o "$TMP/app.o"
for source in "$ENGINE/ecophon.c" "$HERE/cyd_endpoint.c" "$HERE/arithmetic.c"; do
    "$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffreestanding -fno-builtin -ffunction-sections \
        -I"$PLATFORM/include" -I"$HERE" -Wall -Wextra -Werror -c "$source" -o "$TMP/$(basename "$source" .c).o"
done
for source in firmware/crt0.S firmware/hal/fm1_vec.S firmware/hal/fm1_isr.S; do
    "$TC/clang" -target pi32v2 -mcpu=ac791n -c "$source" -o "$TMP/$(basename "$source" .S).o"
done
"$TC/ld.lld" --gc-sections -e _start -T firmware/app.ld -Map="$RES/ecophon.map" \
    "$TMP/crt0.o" "$TMP/fm1_vec.o" "$TMP/fm1_isr.o" "$TMP/app.o" "$TMP/ecophon.o" "$TMP/cyd_endpoint.o" "$TMP/arithmetic.o" -o "$TMP/ecophon.elf"
test -z "$("$TC/llvm-nm" -u "$TMP/ecophon.elf")"
"$TC/llvm-size" -A "$TMP/ecophon.elf" | tee "$RES/target-size.txt"
"$TC/llvm-readelf" -h -l "$TMP/ecophon.elf" > "$RES/target-elf.txt"
"$TC/llvm-nm" -S --defined-only "$TMP/ecophon.elf" > "$RES/symbols.txt"
# Attribute the observed edge against the exact linked instructions.
"$TC/llvm-objdump" -d "$TMP/ecophon.elf" > "$RES/target-disassembly.txt"
test -s "$RES/target-disassembly.txt"
read -r PANEL PANEL_SIZE < <(awk '$NF=="panel" {print $1, $2}' "$RES/symbols.txt")
read -r EPOCH EPOCH_SIZE < <(awk '$NF=="cyd_config_epoch" {print $1, $2}' "$RES/symbols.txt")
test "$((16#$PANEL_SIZE))" = 148
test "$((16#$EPOCH_SIZE))" = 4
# app_audio is inlined in the exact optimized target. Observe the owning ISR
# and its existing volatile in_audio flag; do not alter the target binary.
symbol() {
    awk -v name="$1" '$NF==name {addr=$1; size=$2; n++} END {if(n==1 && addr ~ /^[0-9a-fA-F]+$/ && size ~ /^[0-9a-fA-F]+$/) print addr, size; else exit 1}' "$RES/symbols.txt"
}
read -r AUDIO AUDIO_SIZE < <(symbol fm1_alnk0_irq) || { echo "missing/ambiguous audio ISR symbol" >&2; exit 1; }
read -r IN_AUDIO IN_AUDIO_SIZE < <(symbol in_audio) || { echo "missing/ambiguous in_audio symbol" >&2; exit 1; }
test "$((16#$AUDIO_SIZE))" -gt 0
test "$((16#$IN_AUDIO_SIZE))" = 1
printf 'audio_isr=%s size=%s in_audio=%s size=%s\n' "$AUDIO" "$AUDIO_SIZE" "$IN_AUDIO" "$IN_AUDIO_SIZE" | tee "$RES/callback.txt"
printf 'panel=%s size=%s epoch=%s size=%s session_offset=%s\n' "$PANEL" "$PANEL_SIZE" "$EPOCH" "$EPOCH_SIZE" "$SESSION_OFFSET" | tee "$RES/layout.txt"
python3 "$PLATFORM/elf_xip.py" "$TMP/ecophon.elf" "$TMP/ecophon.xip.bin" | tee "$RES/xip.json"

python3 "$ROOT/qualification/staged-tx-witness-082/overlay.py" "$TMP/emu"
mkdir -p "$TMP/harness/src"
cp "$ROOT/qualification/audio-epoch-witness-083/main.rs" "$TMP/harness/src/main.rs"
cat > "$TMP/harness/Cargo.toml" <<MANIFEST
[package]
name = "ecophon-config-probe"
version = "0.1.0"
edition = "2021"
[dependencies]
fm1-soc = { path = "$TMP/emu/crates/fm1-soc" }
fm1-core = { path = "$TMP/emu/crates/fm1-core" }
[profile.release]
opt-level = 3
MANIFEST
cargo build --release --offline --manifest-path "$TMP/harness/Cargo.toml" 2>&1 | tee "$RES/rust-build.txt"
# The target build must exactly match the already qualified PLATFORM081 XIP.
printf '%s  %s\n' 72073996b72a42218c4a169a45b1abfb0f14c8b20648e114af003108f7c5b981 "$TMP/ecophon.xip.bin" | sha256sum -c -
status=0
timeout 600 "$TMP/harness/target/release/ecophon-config-probe" "$TMP/ecophon.xip.bin" "$PANEL" "$EPOCH" "$AUDIO" "$AUDIO_SIZE" "$SESSION_OFFSET" "$IN_AUDIO" > "$RES/probe.txt" 2>&1 || status=$?
cat "$RES/probe.txt"
echo "$status" > "$RES/exit-status.txt"
# Require a unique verdict for every missing phase, not just a success marker.
if [ "$status" = 0 ] && grep -qx 'PASS missing original phase rows' "$RES/probe.txt"; then
  python3 - "$RES/probe.txt" <<'PHASES'
import re, sys
from pathlib import Path
rows = re.findall(r'^PHASE_VERDICT kind=(\d+) phase=(\d+) .* pass=(true|false)$', Path(sys.argv[1]).read_text(), re.M)
expected={(k,p) for k in (1,2) for p in range(1,16)}
assert len(rows)==30 and {(int(k),int(p)) for k,p,_ in rows}==expected
assert all(ok=='true' for _,_,ok in rows)
PHASES
  echo 'PASS: 30 missing original phase rows (phase-zero applicability remains QA-owned)' | tee "$RES/verdict.txt"
else
  echo 'UNQUALIFIED: missing, failed or ambiguous phase rows' | tee "$RES/verdict.txt"
  exit 2
fi
