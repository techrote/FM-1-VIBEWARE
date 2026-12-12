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
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
RES="$ROOT/ecophon-usb-results"
mkdir -p "$RES"
checkout() {
    git init -q "$2"
    git -C "$2" remote add origin "$1"
    git -C "$2" fetch --depth=1 origin "$3"
    git -C "$2" checkout --detach FETCH_HEAD
    test "$(git -C "$2" rev-parse HEAD)" = "$3"
}
printf 'candidate=%s\ncandidate_tree=%s\ncydaux=%s\ndinghy=%s\nemulator=%s\ntoolchain_archive=%s\n' \
    "$(git -C "$ROOT" rev-parse HEAD)" "$(git -C "$ROOT" rev-parse 'HEAD^{tree}')" "$CYD" "$DINGHY" "$EMU" "$TC_SHA" > "$RES/pins.txt"
checkout https://github.com/techrote/FM-1-CYDaux.git "$TMP/cydaux" "$CYD"
# Changed-scope native test: the same full C++ codec used by the virtual route.
for CC in gcc clang; do
    if [ "$CC" = gcc ]; then CXX=g++; else CXX=clang++; fi
    flags=(-O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all)
    inc=(-I"$TEST" -I"$HERE" -I"$PLATFORM" -I"$ENGINE" -I"$TMP/cydaux/include")
    "$CC" -std=c11 "${flags[@]}" "${inc[@]}" -c "$TEST/test_paired_codec.c" -o "$TMP/native-test.o"
    "$CC" -std=c11 "${flags[@]}" "${inc[@]}" -c "$HERE/cyd_endpoint.c" -o "$TMP/native-endpoint.o"
    "$CC" -std=c11 "${flags[@]}" "${inc[@]}" -c "$ENGINE/ecophon.c" -o "$TMP/native-engine.o"
    "$CXX" -std=c++17 "${flags[@]}" "${inc[@]}" "$ROOT/qualification/ecophon_paired_codec.cpp" \
        "$TMP/cydaux/src/companion.cpp" "$TMP/native-test.o" "$TMP/native-endpoint.o" "$TMP/native-engine.o" -o "$TMP/host-$CC"
    "$TMP/host-$CC" | tee "$RES/paired-host-$CC.txt"
done
# Full original companion source, not reconstructed frame helpers.
for source in "$ROOT/qualification/ecophon_paired_codec.cpp" "$TMP/cydaux/src/companion.cpp"; do
    g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic -I"$TMP/cydaux/include" \
        -c "$source" -o "$TMP/$(basename "$source" .cpp).o"
done
ar rcs "$TMP/libecopair.a" "$TMP/ecophon_paired_codec.o" "$TMP/companion.o"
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
python3 "$HERE/test_ota_epoch.py" "$TMP/source" | tee "$RES/ota-epoch-native.txt"
python3 "$HERE/prepare_config_epoch.py" "$TMP/source"
python3 "$HERE/prepare_ota_epoch.py" "$TMP/source"
python3 "$HERE/prepare_ecophon_rx_epoch.py" "$TMP/source"
cp "$PLATFORM/ecophon_app.c" "$TMP/source/firmware/src/dinghy.c"
cd "$TMP/source"
"$TC/clang" -target pi32v2 -mcpu=ac791n -Os -ffunction-sections -fno-builtin -Wall -Wno-unused-function \
    -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -I"$ENGINE" -I"$HERE" -I"$PLATFORM" -I"$PLATFORM/include" \
    -DVIBEWARE_ECOPHON_CYD_CANDIDATE=1 -DAPP_VER='"dev"' -DFELUCCA_ID='"FM-1_990"' -c firmware/src/dinghy.c -o "$TMP/app.o"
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
python3 "$PLATFORM/elf_xip.py" "$TMP/ecophon.elf" "$TMP/ecophon.xip.bin" | tee "$RES/xip.json"
mkdir -p "$TMP/harness/src"
cp "$ROOT/qualification/ecophon_paired_usb.rs" "$TMP/harness/src/main.rs"
cat > "$TMP/harness/build.rs" <<'BUILD'
fn main() {
    println!("cargo:rustc-link-search=native={}",std::env::var("ECO_PAIR_LIB").unwrap());
    println!("cargo:rustc-link-lib=static=ecopair");
    println!("cargo:rustc-link-lib=dylib=stdc++");
}
BUILD
export ECO_PAIR_LIB="$TMP"
cat > "$TMP/harness/Cargo.toml" <<MANIFEST
[package]
name = "ecophon-cyd-usb"
version = "0.1.0"
edition = "2021"
[dependencies]
fm1-soc = { path = "$TMP/emu/crates/fm1-soc" }
fm1-core = { path = "$TMP/emu/crates/fm1-core" }
[profile.release]
opt-level = 3
MANIFEST
cargo build --release --offline --manifest-path "$TMP/harness/Cargo.toml"
timeout 600 "$TMP/harness/target/release/ecophon-cyd-usb" "$TMP/ecophon.xip.bin" "$RES" | tee "$RES/paired-virtual-usb.txt"
# Deliberately no ELF/XIP or emulator binary in results.
