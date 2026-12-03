#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
HERE="$ROOT/platform/emulator"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
RES="$ROOT/platform-results"
mkdir "$RES"
DINGHY=92f17b28f2d05f2f78fd1b160b58475d518902c8
MHAC=cc132a43b27c1d9f23bf50bca224567af49e208e
EMU=736aded65c8e2e9d652cf595fca248734483a877
CORE=a08c66afd7471f0c320d415cde730a0abf422c36
ECO=2a15c3f3fe024367804a220674980e16b9698c23
XENO=6f6cbee016631eb06557addd232b728079a67388
TC_SHA=cb896562418a2be93edb9bac26af4bc81a106a32974002a78e6b9fc203c93990
checkout() {
  git init -q "$2"
  git -C "$2" remote add origin "$1"
  git -C "$2" fetch --depth=1 origin "$3"
  git -C "$2" checkout --detach FETCH_HEAD
  test "$(git -C "$2" rev-parse HEAD)" = "$3"
}
for cc in gcc clang; do
  "$cc" -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all -O2 "$HERE/test_rate.c" -o "$TMP/rate"
  "$TMP/rate" | tee "$RES/rate-$cc.txt"
done
python3 "$HERE/test_elf.py" 2>&1 | tee "$RES/elf-tests.txt"
python3 "$HERE/grimoire_gesture_witness.py" --test 2>&1 | tee "$RES/grimoire-gesture-tests.txt"
checkout https://github.com/zvenson/dinghy.git "$TMP/dinghy" "$DINGHY"
checkout https://github.com/techrote/FM-1-MHAC.git "$TMP/mhac" "$MHAC"
checkout https://github.com/techrote/FM-1-VIBEWARE.git "$TMP/core" "$CORE"
checkout https://github.com/joakimeriksson/fm1-emu.git "$TMP/emu" "$EMU"
printf 'platform=%s\ndinghy=%s\nmhac=%s\nemu=%s\ncore=%s\ntoolchain_archive_sha256=%s\n' "$(git -C "$ROOT" rev-parse HEAD)" "$DINGHY" "$MHAC" "$EMU" "$CORE" "$TC_SHA" > "$RES/pins.txt"
curl -fL --retry 2 --max-time 180 -o "$TMP/tc.tar.xz" https://github.com/jvitkauskas/pi32v2-llvm/releases/download/pi32v2-23.1.5-2/pi32v2-llvm-23.1.5-2-linux-x64.tar.xz
printf '%s  %s\n' "$TC_SHA" "$TMP/tc.tar.xz" | sha256sum -c -
mkdir "$TMP/tc" "$TMP/source"
tar -xJf "$TMP/tc.tar.xz" -C "$TMP/tc" --strip-components=1
TC="$TMP/tc/bin"
"$TC/clang" --version | tee "$RES/compiler.txt"
# Reproduce reference in its own checkout with its existing tools. No copying into VIBEWARE.
(
 cd "$TMP/mhac/experiments/scope-weave-005"
 sh qualify_target.sh "$TMP/dinghy" "$TMP/tc.tar.xz" "$TMP/scope"
 sh qualify_link.sh "$TMP/dinghy" "$TMP/tc.tar.xz" "$TMP/scope"
) > "$RES/reference-build.txt" 2>&1
python3 "$TMP/mhac/emulator-qualification-001/elf_to_xip.py" "$TMP/scope/candidate.elf" "$TMP/reference.xip.bin" | tee "$RES/reference-xip.json"
python3 "$HERE/elf_xip.py" "$TMP/scope/candidate.elf" "$TMP/reference-new.xip.bin" | tee "$RES/reference-converter.json"
cmp "$TMP/reference.xip.bin" "$TMP/reference-new.xip.bin"
# Original instrument is fetched at its exact candidate head, not vendored or changed.
git -C "$TMP/dinghy" archive "$DINGHY" | tar -x -C "$TMP/source"
cd "$TMP/source"
ORBIT="$TMP/core/instruments/grimoire"
for cc in gcc clang; do
  "$cc" -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -I"$ORBIT" "$HERE/test_grimoire_panel_runtime.c" "$ORBIT/orbit.c" -o "$TMP/grimoire-panel"
  "$TMP/grimoire-panel" | tee "$RES/grimoire-panel-$cc.txt"
done
cp "$HERE/grimoire_app.c" firmware/src/dinghy.c
"$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffunction-sections -fno-builtin -Wall -Wno-unused-function -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -I"$ORBIT" -I"$HERE" -DAPP_VER='"dev"' -DFELUCCA_ID='"FM-1_990"' -c firmware/src/dinghy.c -o "$TMP/app.o"
"$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffreestanding -fno-builtin -ffunction-sections -I"$HERE/include" -Wall -Wextra -Werror -c "$ORBIT/orbit.c" -o "$TMP/orbit.o"
for src in firmware/crt0.S firmware/hal/fm1_vec.S firmware/hal/fm1_isr.S; do
  "$TC/clang" -target pi32v2 -mcpu=ac791n -c "$src" -o "$TMP/$(basename "$src" .S).o"
done
"$TC/ld.lld" --gc-sections -e _start -T firmware/app.ld -Map="$RES/grimoire.map" "$TMP/crt0.o" "$TMP/fm1_vec.o" "$TMP/fm1_isr.o" "$TMP/app.o" "$TMP/orbit.o" -o "$TMP/grimoire.elf"
"$TC/llvm-readelf" -h -l "$TMP/grimoire.elf" | tee "$RES/grimoire-elf.txt"
"$TC/llvm-size" -A "$TMP/grimoire.elf" | tee "$RES/grimoire-size.txt"
test -z "$("$TC/llvm-nm" -u "$TMP/grimoire.elf")"
python3 "$HERE/elf_xip.py" "$TMP/grimoire.elf" "$TMP/grimoire.xip.bin" | tee "$RES/grimoire-xip.json"
rustup toolchain install 1.95.0 --profile minimal
rustup run 1.95.0 cargo build --release --locked -p fm1-emu --manifest-path "$TMP/emu/Cargo.toml"
EXE="$TMP/emu/target/release/fm1-emu"
python3 "$HERE/case_budget.py" --test
run_case() {
  local image="$1" name="$2" part="$3" note="$4"
  local keys="${5:-600-700:N$note,900-1000:PLAY,3600-3700:HOME}"
  local ms="${6:-4500}"
  local dir="$TMP/run-$name"
  local -a snapshots=()
  case "$name" in
    eco-*|chrono-*) snapshots=(--snap 1200,2400) ;;
  esac
  mkdir -p "$dir/work"
  local budget started rc=0
  budget=$(python3 "$HERE/case_budget.py" "$ms")
  started=$SECONDS
  (
    cd "$dir"
    FM1_LCD_TIMED=1 timeout "$budget" "$EXE" --bin "$image" --entry 0x02000120 --ms "$ms" --keys "$keys" --flash-chip "$part" --wav "$RES/$name.wav" "${snapshots[@]}" --quiet
  ) > "$RES/$name.log" 2>&1 || rc=$?
  printf '{"emulated_ms":%s,"timeout_s":%s,"elapsed_s":%s,"exit_code":%s}\n' "$ms" "$budget" "$((SECONDS-started))" "$rc" > "$RES/$name-watchdog.json"
  if (( rc != 0 )); then return "$rc"; fi
  python3 "$TMP/mhac/emulator-qualification-001/analyze_wav.py" "$RES/$name.wav" --require-audio --silent-tail-ms 500 | tee "$RES/$name.json"
  # Ensure a substantial capture, not a truncated file that happens to end in silence.
  python3 -c 'import sys,wave; w=wave.open(sys.argv[1]); assert w.getnframes() >= 44100*(int(sys.argv[2])-500)//1000' "$RES/$name.wav" "$ms"
  if (( ${#snapshots[@]} )); then
    for ms in 1200 2400; do
      test -s "$dir/work/lcd_$ms.bmp"
      cp "$dir/work/lcd_$ms.bmp" "$RES/$name-lcd-$ms.bmp"
    done
  fi
}
# Interventions occur at 1700ms emulator time, during active playback. The
# capture starts after initialization; these deliberately separated windows
# use the measured prior ~0.42s capture offset, not wall-clock time.
live_contrast() {
  python3 - "$RES/$1.wav" "$RES/$2.wav" <<'PY'
import json, sys, wave
with wave.open(sys.argv[1], 'rb') as a, wave.open(sys.argv[2], 'rb') as b:
    assert (a.getnchannels(),a.getsampwidth(),a.getframerate(),a.getnframes()) == (b.getnchannels(),b.getsampwidth(),b.getframerate(),b.getnframes())
    assert a.getnchannels()==2 and a.getsampwidth()==2 and a.getframerate()==44100
    prefix_a,prefix_b=a.readframes(44100),b.readframes(44100)
    assert prefix_a==prefix_b and any(prefix_a), 'pre-intervention active PCM mismatch or silence'
    a.setpos(92610); b.setpos(92610)
    post_a,post_b=a.readframes(39690),b.readframes(39690)
    assert len(post_a)==len(post_b)==39690*4 and post_a!=post_b, 'post-intervention PCM aliased'
    print(json.dumps(dict(baseline=sys.argv[1], intervention=sys.argv[2], prefix_frames=44100, post_start_frame=92610, post_frames=39690, changed_stereo_frames=sum(post_a[i:i+4]!=post_b[i:i+4] for i in range(0,len(post_a),4)))))
PY
}
run_case "$TMP/reference.xip.bin" scope-reference p25q80 3
printf '%s  %s\n' 7bc82e8e554a31635f830358ac01539fad08796b7636af85521fbdfe5437104b "$RES/scope-reference.wav" | sha256sum -c -
run_case "$TMP/grimoire.xip.bin" orbit-n3 p25q80 3
run_case "$TMP/grimoire.xip.bin" orbit-n3-repeat p25q80 3
run_case "$TMP/grimoire.xip.bin" orbit-n9 p25q80 9
run_case "$TMP/grimoire.xip.bin" orbit-n3-uc25 uc25hq80 3
cmp "$RES/orbit-n3.wav" "$RES/orbit-n3-repeat.wav"
cmp "$RES/orbit-n3.wav" "$RES/orbit-n3-uc25.wav"
if cmp -s "$RES/orbit-n3.wav" "$RES/orbit-n9.wav"; then
  echo "FAIL: distinct panel pitch commands aliased" >&2; exit 1
fi
run_case "$TMP/grimoire.xip.bin" orbit-ribbon p25q80 3 "600-700:N3,900-1000:PLAY,1800-1900:SEQ,3600-3700:HOME"
run_case "$TMP/grimoire.xip.bin" orbit-ribbon-repeat p25q80 3 "600-700:N3,900-1000:PLAY,1800-1900:SEQ,3600-3700:HOME"
cmp "$RES/orbit-ribbon.wav" "$RES/orbit-ribbon-repeat.wav"
python3 "$HERE/grimoire_gesture_witness.py" "$RES" | tee "$RES/grimoire-gesture-witness.txt"
echo "actual reference control + Grimoire PCM repeat, alternate flash model, pitch contrast, autonomous Ribbon and HOME tail PASS" | tee "$RES/result.txt"
# No executable or raw XIP uploads until combined distribution rights are resolved.

# Each downstream target runs in a strict subshell; a failure cannot suppress
# the other target's evidence. The parent still fails if either fails.
run_ecophon() (
trap - EXIT
set -e
# Second consumer; retain all first-consumer and reference gates above.
checkout https://github.com/techrote/FM-1-VIBEWARE.git "$TMP/eco-core" "$ECO"
ENGINE="$TMP/eco-core/instruments/ecophon"
printf 'ecophon_core=%s\n' "$ECO" >> "$RES/pins.txt"
for cc in gcc clang; do
  "$cc" -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" "$HERE/test_ecophon_runtime.c" "$ENGINE/ecophon.c" -o "$TMP/test-eco"
  "$TMP/test-eco" | tee "$RES/ecophon-adapter-$cc.txt"
  "$cc" -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" "$HERE/test_ecophon_panel_runtime.c" "$ENGINE/ecophon.c" -o "$TMP/test-eco-panel"
  "$TMP/test-eco-panel" | tee "$RES/ecophon-panel-$cc.txt"
  for fixture in eco_full_producer eco_held_producer; do
    mkdir -p "$TMP/$fixture"
    cp "$HERE/ecophon_app.c" "$HERE/tests/$fixture/platform.c" "$HERE/tests/$fixture/test_producer.c" "$TMP/$fixture/"
    "$cc" -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" -I"$HERE" "$TMP/$fixture/test_producer.c" "$ENGINE/ecophon.c" -o "$TMP/test-$fixture"
    "$TMP/test-$fixture" | tee "$RES/$fixture-$cc.txt"
  done
done
cp "$HERE/ecophon_app.c" firmware/src/dinghy.c
"$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffunction-sections -fno-builtin -Wall -Wno-unused-function -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -I"$ENGINE" -I"$HERE" -I"$HERE/include" -DAPP_VER='"dev"' -DFELUCCA_ID='"FM-1_990"' -c firmware/src/dinghy.c -o "$TMP/eco-app.o"
"$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffreestanding -fno-builtin -ffunction-sections -I"$HERE/include" -Wall -Wextra -Werror -c "$ENGINE/ecophon.c" -o "$TMP/eco.o"
"$TC/ld.lld" --gc-sections -e _start -T firmware/app.ld -Map="$RES/ecophon.map" "$TMP/crt0.o" "$TMP/fm1_vec.o" "$TMP/fm1_isr.o" "$TMP/eco-app.o" "$TMP/eco.o" -o "$TMP/ecophon.elf"
"$TC/llvm-readelf" -h -l "$TMP/ecophon.elf" | tee "$RES/ecophon-elf.txt"
"$TC/llvm-size" -A "$TMP/ecophon.elf" | tee "$RES/ecophon-size.txt"
test -z "$("$TC/llvm-nm" -u "$TMP/ecophon.elf")"
python3 "$HERE/elf_xip.py" "$TMP/ecophon.elf" "$TMP/ecophon.xip.bin" | tee "$RES/ecophon-xip.json"
run_case "$TMP/ecophon.xip.bin" eco-low p25q80 3
run_case "$TMP/ecophon.xip.bin" eco-low-repeat p25q80 3
run_case "$TMP/ecophon.xip.bin" eco-high p25q80 24
run_case "$TMP/ecophon.xip.bin" eco-scarcity p25q80 3 "600-700:N3,900-1000:PLAY,1700-1900:SCL,3600-3700:HOME"
run_case "$TMP/ecophon.xip.bin" eco-scarcity-repeat p25q80 3 "600-700:N3,900-1000:PLAY,1700-1900:SCL,3600-3700:HOME"
cmp "$RES/eco-scarcity.wav" "$RES/eco-scarcity-repeat.wav"
live_contrast eco-low eco-scarcity | tee "$RES/eco-preset-intervention.json"
run_case "$TMP/ecophon.xip.bin" eco-tide p25q80 3 "600-700:N3,900-1000:PLAY,1700-1900:SEQ,3600-3700:HOME"
run_case "$TMP/ecophon.xip.bin" eco-tide-repeat p25q80 3 "600-700:N3,900-1000:PLAY,1700-1900:SEQ,3600-3700:HOME"
cmp "$RES/eco-tide.wav" "$RES/eco-tide-repeat.wav"
live_contrast eco-low eco-tide | tee "$RES/eco-tide-intervention.json"
run_case "$TMP/ecophon.xip.bin" eco-memory-chord-control p25q80 3 "600-700:N3,900-1000:PLAY,1200-1300:EDIT,1400-1500:N0,1600-1700:EDIT,1800-1900:N24,2000-2100:EDIT,2300-2600:N9,3600-3700:HOME"
run_case "$TMP/ecophon.xip.bin" eco-memory-chord-refused p25q80 3 "600-700:N3,900-1000:PLAY,1200-1300:EDIT,1400-1500:N0,1600-1700:EDIT,1800-1900:N24,2000-2100:EDIT,2300-2600:N9,2400-2500:N2,3600-3700:HOME"
run_case "$TMP/ecophon.xip.bin" eco-memory-solitary-recall p25q80 3 "600-700:N3,900-1000:PLAY,1200-1300:EDIT,1400-1500:N0,1600-1700:EDIT,1800-1900:N24,2000-2100:EDIT,2400-2500:N2,3600-3700:HOME"
cmp "$RES/eco-memory-chord-control.wav" "$RES/eco-memory-chord-refused.wav"
live_contrast eco-memory-chord-control eco-memory-solitary-recall | tee "$RES/eco-memory-solitary-intervention.json"
cmp "$RES/eco-low.wav" "$RES/eco-low-repeat.wav"
for other in eco-high eco-scarcity; do
  if cmp -s "$RES/eco-low.wav" "$RES/$other.wav"; then
    echo "FAIL: Ecophon panel control aliased: $other" >&2; exit 1
  fi
done
echo "Ecophon actual target PCM repeat, pressure and preset contrast, HOME tail PASS" | tee "$RES/ecophon-result.txt"

)

run_chronomorph() (
trap - EXIT
set -e
# Third consumer. Preserve all gates while collecting independent evidence.
CHRONO=fc82c04090d0d54fe33e7fe147af02002cf5f80d
checkout https://github.com/techrote/FM-1-VIBEWARE.git "$TMP/chrono-core" "$CHRONO"
ENGINE="$TMP/chrono-core/instruments/chronomorph"
printf 'chronomorph_core=%s\n' "$CHRONO" >> "$RES/pins.txt"
for cc in gcc clang; do
  "$cc" -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" "$HERE/test_chrono_runtime.c" "$ENGINE/chrono.c" -o "$TMP/test-chrono"
  "$TMP/test-chrono" | tee "$RES/chronomorph-adapter-$cc.txt"
  "$cc" -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" "$HERE/test_chrono_performance_rate.c" "$ENGINE/chrono.c" -o "$TMP/test-chrono-performance-rate"
  "$TMP/test-chrono-performance-rate" | tee "$RES/chronomorph-performance-rate-$cc.txt"
  "$cc" -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" "$HERE/test_chrono_score_rate.c" "$ENGINE/chrono.c" -o "$TMP/test-chrono-score-rate"
  "$TMP/test-chrono-score-rate" | tee "$RES/chronomorph-score-rate-$cc.txt"
  "$cc" -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" "$HERE/test_chrono_ingress.c" "$ENGINE/chrono.c" -o "$TMP/test-chrono-ingress"
  "$TMP/test-chrono-ingress" | tee "$RES/chronomorph-ingress-$cc.txt"
  "$cc" -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" "$HERE/test_chrono_panel_events.c" "$ENGINE/chrono.c" -o "$TMP/test-chrono-panel-events"
  "$TMP/test-chrono-panel-events" | tee "$RES/chronomorph-panel-events-$cc.txt"
  "$cc" -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" "$HERE/test_chrono_edit_ingress.c" "$ENGINE/chrono.c" -o "$TMP/test-chrono-edit-ingress"
  "$TMP/test-chrono-edit-ingress" | tee "$RES/chronomorph-edit-ingress-$cc.txt"
  "$cc" -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" "$HERE/test_chrono_pattern_toggle.c" "$ENGINE/chrono.c" -o "$TMP/test-chrono-pattern-toggle"
  "$TMP/test-chrono-pattern-toggle" | tee "$RES/chronomorph-pattern-toggle-$cc.txt"
  "$cc" -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" "$HERE/test_chrono_relative_panel.c" "$ENGINE/chrono.c" -o "$TMP/test-chrono-relative"
  "$TMP/test-chrono-relative" | tee "$RES/chronomorph-relative-panel-$cc.txt"
  mkdir -p "$TMP/chrono-producer"
  cp "$HERE/chrono_app.c" "$HERE/tests/chrono_producer/platform.c" "$HERE/tests/chrono_producer/test_producer.c" "$TMP/chrono-producer/"
  "$cc" -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" -I"$HERE" "$TMP/chrono-producer/test_producer.c" "$ENGINE/chrono.c" -o "$TMP/test-chrono-producer"
  "$TMP/test-chrono-producer" | tee "$RES/chronomorph-producer-$cc.txt"
done
cp "$HERE/chrono_app.c" firmware/src/dinghy.c
"$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffunction-sections -fno-builtin -Wall -Wno-unused-function -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -I"$ENGINE" -I"$HERE" -I"$HERE/include" -DAPP_VER='"dev"' -DFELUCCA_ID='"FM-1_990"' -c firmware/src/dinghy.c -o "$TMP/chrono-app.o"
"$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffreestanding -fno-builtin -ffunction-sections -I"$HERE/include" -Wall -Wextra -Werror -c "$ENGINE/chrono.c" -o "$TMP/chrono.o"
"$TC/ld.lld" --gc-sections -e _start -T firmware/app.ld -Map="$RES/chronomorph.map" "$TMP/crt0.o" "$TMP/fm1_vec.o" "$TMP/fm1_isr.o" "$TMP/chrono-app.o" "$TMP/chrono.o" -o "$TMP/chronomorph.elf"
"$TC/llvm-readelf" -h -l "$TMP/chronomorph.elf" | tee "$RES/chronomorph-elf.txt"
"$TC/llvm-size" -A "$TMP/chronomorph.elf" | tee "$RES/chronomorph-size.txt"
test -z "$("$TC/llvm-nm" -u "$TMP/chronomorph.elf")"
python3 "$HERE/elf_xip.py" "$TMP/chronomorph.elf" "$TMP/chronomorph.xip.bin" | tee "$RES/chronomorph-xip.json"
run_case "$TMP/chronomorph.xip.bin" chrono-low p25q80 3
run_case "$TMP/chronomorph.xip.bin" chrono-low-repeat p25q80 3
run_case "$TMP/chronomorph.xip.bin" chrono-warp p25q80 24
run_case "$TMP/chronomorph.xip.bin" chrono-preset p25q80 3 "600-700:N3,900-1000:PLAY,1700-1900:SCL,3600-3700:HOME"
run_case "$TMP/chronomorph.xip.bin" chrono-preset-repeat p25q80 3 "600-700:N3,900-1000:PLAY,1700-1900:SCL,3600-3700:HOME"
cmp "$RES/chrono-preset.wav" "$RES/chrono-preset-repeat.wav"
live_contrast chrono-low chrono-preset | tee "$RES/chrono-preset-intervention.json"
run_case "$TMP/chronomorph.xip.bin" chrono-tempo p25q80 3 "600-700:N3,900-1000:PLAY,1700:K1:+12,3600-3700:HOME"
live_contrast chrono-low chrono-tempo | tee "$RES/chrono-tempo-intervention.json"
run_case "$TMP/chronomorph.xip.bin" chrono-score p25q80 3 "600-700:N3,900-1000:PLAY,1700-1900:SEQ,3600-3700:HOME"
live_contrast chrono-low chrono-score | tee "$RES/chrono-score-intervention.json"
run_case "$TMP/chronomorph.xip.bin" chrono-pattern p25q80 3 "600-700:N3,900-1000:PLAY,1700-1800:EDIT,1900-2000:N0,2100-2200:N1,2300-2400:N2,3600-3700:HOME"
live_contrast chrono-low chrono-pattern | tee "$RES/chrono-pattern-intervention.json"
run_case "$TMP/chronomorph.xip.bin" chrono-rotate p25q80 3 "600-700:N3,900-1000:PLAY,1500-1600:EDIT,1700:K1:+1,3600-3700:HOME"
run_case "$TMP/chronomorph.xip.bin" chrono-rotate-repeat p25q80 3 "600-700:N3,900-1000:PLAY,1500-1600:EDIT,1700:K1:+1,3600-3700:HOME"
cmp "$RES/chrono-rotate.wav" "$RES/chrono-rotate-repeat.wav"
live_contrast chrono-low chrono-rotate | tee "$RES/chrono-rotate-intervention.json"
run_case "$TMP/chronomorph.xip.bin" chrono-density p25q80 3 "600-700:N3,900-1000:PLAY,1500-1600:EDIT,1700:K2:+2,3600-3700:HOME"
run_case "$TMP/chronomorph.xip.bin" chrono-density-repeat p25q80 3 "600-700:N3,900-1000:PLAY,1500-1600:EDIT,1700:K2:+2,3600-3700:HOME"
cmp "$RES/chrono-density.wav" "$RES/chrono-density-repeat.wav"
live_contrast chrono-low chrono-density | tee "$RES/chrono-density-intervention.json"
run_case "$TMP/chronomorph.xip.bin" chrono-score-natural p25q80 3 "900-1000:SEQ" 14500
python3 - "$RES/chrono-score-natural.wav" <<'PY_SCORE' | tee "$RES/chrono-score-natural.json"
import json, sys, wave
with wave.open(sys.argv[1], 'rb') as w:
    assert (w.getnchannels(),w.getsampwidth(),w.getframerate()) == (2,2,44100)
    counts=[]
    for t in (1,5,9):
        w.setpos(t*44100)
        raw=w.readframes(2*44100)
        assert len(raw)==2*44100*4
        n=sum(raw[i:i+4]!=b'\x00'*4 for i in range(0,len(raw),4))
        assert n>0, 'missing sounding score cue'
        counts.append(n)
    w.setpos(13*44100)
    tail=w.readframes(w.getnframes()-13*44100)
    assert len(tail)>=22050*4 and not any(tail), 'natural score completion or no-restart gate failed'
    print(json.dumps(dict(cue_window_nonzero_frames=counts, silent_after_13s_frames=len(tail)//4)))
PY_SCORE
cmp "$RES/chrono-low.wav" "$RES/chrono-low-repeat.wav"
for other in chrono-warp chrono-preset chrono-tempo chrono-score chrono-pattern; do
  if cmp -s "$RES/chrono-low.wav" "$RES/$other.wav"; then
    echo "FAIL: Chronomorph panel control aliased: $other" >&2; exit 1
  fi
done
echo "Chronomorph actual target PCM repeat, warp, preset, live tempo contrast and HOME tail PASS" | tee "$RES/chronomorph-result.txt"

)

run_xeno() (
trap - EXIT
set -e
checkout https://github.com/techrote/FM-1-VIBEWARE.git "$TMP/xeno-core" "$XENO"
ENGINE="$TMP/xeno-core/instruments/xenoresonator"
printf 'xenoresonator_core=%s\n' "$XENO" >> "$RES/pins.txt"
for cc in gcc clang; do
  "$cc" -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" "$HERE/test_xeno_panel_runtime.c" "$ENGINE/xeno.c" -o "$TMP/test-xeno-panel"
  "$TMP/test-xeno-panel" | tee "$RES/xeno-panel-$cc.txt"
  "$cc" -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" "$HERE/test_xeno_idle_journey.c" "$ENGINE/xeno.c" -o "$TMP/test-xeno-idle"
  "$TMP/test-xeno-idle" | tee "$RES/xeno-idle-$cc.txt"
  "$cc" -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" "$HERE/test_xeno_panel_memory.c" "$ENGINE/xeno.c" -o "$TMP/test-xeno-memory"
  "$TMP/test-xeno-memory" | tee "$RES/xeno-memory-$cc.txt"
  mkdir -p "$TMP/xeno-producer"
  cp "$HERE/xeno_app.c" "$HERE/tests/xeno_producer/platform.c" "$HERE/tests/xeno_producer/test_producer.c" "$TMP/xeno-producer/"
  "$cc" -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all -O2 -I"$ENGINE" -I"$HERE" "$TMP/xeno-producer/test_producer.c" "$ENGINE/xeno.c" -o "$TMP/test-xeno-producer"
  "$TMP/test-xeno-producer" | tee "$RES/xeno-producer-$cc.txt"
done
cp "$HERE/xeno_app.c" firmware/src/dinghy.c
"$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffunction-sections -fno-builtin -Wall -Wno-unused-function -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -I"$ENGINE" -I"$HERE" -I"$HERE/include" -DAPP_VER='"dev"' -DFELUCCA_ID='"FM-1_990"' -c firmware/src/dinghy.c -o "$TMP/xeno-app.o"
"$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffreestanding -fno-builtin -ffunction-sections -I"$HERE/include" -Wall -Wextra -Werror -c "$ENGINE/xeno.c" -o "$TMP/xeno.o"
"$TC/ld.lld" --gc-sections -e _start -T firmware/app.ld -Map="$RES/xenoresonator.map" "$TMP/crt0.o" "$TMP/fm1_vec.o" "$TMP/fm1_isr.o" "$TMP/xeno-app.o" "$TMP/xeno.o" -o "$TMP/xenoresonator.elf"
"$TC/llvm-readelf" -h -l "$TMP/xenoresonator.elf" | tee "$RES/xenoresonator-elf.txt"
"$TC/llvm-size" -A "$TMP/xenoresonator.elf" | tee "$RES/xenoresonator-size.txt"
test -z "$("$TC/llvm-nm" -u "$TMP/xenoresonator.elf")"
python3 "$HERE/elf_xip.py" "$TMP/xenoresonator.elf" "$TMP/xenoresonator.xip.bin" | tee "$RES/xenoresonator-xip.json"
run_case "$TMP/xenoresonator.xip.bin" xeno-base p25q80 3 "600-700:N3,900-1000:PLAY,2800-2900:N3,3600-3700:HOME"
run_case "$TMP/xenoresonator.xip.bin" xeno-base-repeat p25q80 3 "600-700:N3,900-1000:PLAY,2800-2900:N3,3600-3700:HOME"
run_case "$TMP/xenoresonator.xip.bin" xeno-journey p25q80 3 "600-700:N3,900-1000:PLAY,1700-1800:SEQ,2800-2900:N3,3600-3700:HOME"
run_case "$TMP/xenoresonator.xip.bin" xeno-journey-repeat p25q80 3 "600-700:N3,900-1000:PLAY,1700-1800:SEQ,2800-2900:N3,3600-3700:HOME"
cmp "$RES/xeno-base.wav" "$RES/xeno-base-repeat.wav"
cmp "$RES/xeno-journey.wav" "$RES/xeno-journey-repeat.wav"
live_contrast xeno-base xeno-journey | tee "$RES/xeno-journey-intervention.json"
run_case "$TMP/xenoresonator.xip.bin" xeno-idle-base p25q80 3 "600-700:N3,2200-2300:PLAY,3600-3700:HOME"
run_case "$TMP/xenoresonator.xip.bin" xeno-idle-journey p25q80 3 "600-700:N3,800-900:SEQ,2200-2300:PLAY,3600-3700:HOME"
run_case "$TMP/xenoresonator.xip.bin" xeno-idle-journey-repeat p25q80 3 "600-700:N3,800-900:SEQ,2200-2300:PLAY,3600-3700:HOME"
cmp "$RES/xeno-idle-journey.wav" "$RES/xeno-idle-journey-repeat.wav"
python3 - "$RES/xeno-idle-base.wav" "$RES/xeno-idle-journey.wav" <<'PY' | tee "$RES/xeno-idle-intervention.json"
import json, sys, wave
with wave.open(sys.argv[1], 'rb') as a, wave.open(sys.argv[2], 'rb') as b:
    assert (a.getnchannels(),a.getsampwidth(),a.getframerate(),a.getnframes()) == (b.getnchannels(),b.getsampwidth(),b.getframerate(),b.getnframes())
    assert (a.getnchannels(),a.getsampwidth(),a.getframerate()) == (2,2,44100)
    prefix_a,prefix_b=a.readframes(44100),b.readframes(44100)
    assert len(prefix_a)==len(prefix_b)==44100*4 and not any(prefix_a) and not any(prefix_b), 'idle prefix not silent'
    # Include the first attack, not just its tail: the measured predecessor
    # ceramic strike is shorter than 0.1s and capture starts after boot.
    a.setpos(44100); b.setpos(44100)
    post_a,post_b=a.readframes(88200),b.readframes(88200)
    assert len(post_a)==len(post_b)==88200*4 and any(post_a) and any(post_b) and post_a!=post_b, 'idle material journey first strike aliased or silent'
    print(json.dumps(dict(silent_prefix_frames=44100,post_start_frame=44100,post_frames=88200,changed_stereo_frames=sum(post_a[i:i+4]!=post_b[i:i+4] for i in range(0,len(post_a),4)))))
PY
run_case "$TMP/xenoresonator.xip.bin" xeno-memory-empty p25q80 3 "600-700:EDIT,800-900:N0,1000-1100:SCL,1200-1300:N3,2400-2500:EDIT,2600-2700:N3,2800-2900:PLAY,3600-3700:HOME"
run_case "$TMP/xenoresonator.xip.bin" xeno-memory-empty-repeat p25q80 3 "600-700:EDIT,800-900:N0,1000-1100:SCL,1200-1300:N3,2400-2500:EDIT,2600-2700:N3,2800-2900:PLAY,3600-3700:HOME"
run_case "$TMP/xenoresonator.xip.bin" xeno-memory-recall p25q80 3 "600-700:EDIT,800-900:N0,1000-1100:SCL,1200-1300:N2,2400-2500:EDIT,2600-2700:N3,2800-2900:PLAY,3600-3700:HOME"
run_case "$TMP/xenoresonator.xip.bin" xeno-memory-recall-repeat p25q80 3 "600-700:EDIT,800-900:N0,1000-1100:SCL,1200-1300:N2,2400-2500:EDIT,2600-2700:N3,2800-2900:PLAY,3600-3700:HOME"
python3 "$HERE/check_xeno_memory_pcm.py" "$RES/xeno-memory-empty.wav" "$RES/xeno-memory-empty-repeat.wav" "$RES/xeno-memory-recall.wav" "$RES/xeno-memory-recall-repeat.wav" | tee "$RES/xeno-memory-intervention.json"
echo "Xenoresonator actual target repeat, material journey restrike contrast and HOME tail PASS" | tee "$RES/xenoresonator-result.txt"
)

# Do not invoke the functions in an if/|| context: Bash would suppress
# errexit inside them. Capture statuses explicitly and aggregate at the end.
set +e
run_ecophon
eco_status=$?
run_chronomorph
chrono_status=$?
run_xeno
xeno_status=$?
set -e
printf 'Ecophon exit=%s\nChronomorph exit=%s\n' "$eco_status" "$chrono_status" | tee "$RES/downstream-status.txt"
printf 'Xenoresonator exit=%s\n' "$xeno_status" | tee "$RES/xeno-status.txt"
if (( eco_status != 0 || chrono_status != 0 || xeno_status != 0 )); then exit 1; fi
