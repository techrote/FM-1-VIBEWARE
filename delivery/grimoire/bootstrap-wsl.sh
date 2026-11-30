#!/usr/bin/env bash
set -euo pipefail
# Build-environment bootstrap only. It never invokes an installer or M-Flasher.
ROOT="${1:-$HOME/grimoire-p0}"
DINGHY_SHA=92f17b28f2d05f2f78fd1b160b58475d518902c8
SDK_TAG=AC79NN_SDK_V1.2.1_2023-12-13
mkdir -p "$ROOT"
if [ ! -d "$ROOT/dinghy/.git" ]; then git clone https://github.com/zvenson/dinghy.git "$ROOT/dinghy"; fi
git -C "$ROOT/dinghy" fetch origin "$DINGHY_SHA"
git -C "$ROOT/dinghy" checkout --detach "$DINGHY_SHA"
test "$(git -C "$ROOT/dinghy" rev-parse HEAD)" = "$DINGHY_SHA"
if [ ! -d "$ROOT/fw-AC79_AIoT_SDK/.git" ]; then
 git clone --depth 1 --branch "$SDK_TAG" https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git "$ROOT/fw-AC79_AIoT_SDK"
fi
export AC79_SDK="$ROOT/fw-AC79_AIoT_SDK"
python3 - <<'PY'
from pathlib import Path
import hashlib,os
root=Path(os.environ["AC79_SDK"])/"cpu/wl82/tools"
want={
"uboot.boot":"4e3b4c220dc96641cb5a723f41e68ce41d5261ae9434bb33fbd7f2c59976ded4",
"cfg_tool.bin":"276579954f076886a6a7694f65dc71c034a63a2c204b76749065c0ac7b010d1b",
"cfg/eq_cfg_hw.bin":"41167491bffed4651750719c973d2758adeb9021a5670d02d6a53c85ed80ea7d"}
for rel,w in want.items():
 p=root/rel
 got=hashlib.sha256(p.read_bytes()).hexdigest()
 if got!=w: raise SystemExit(f"SDK hash mismatch {rel}: {got}")
 print(f"SDK PASS {rel} {got}")
PY
if [ ! -x "$HOME/.jieli/toolchain/pi32v2/bin/clang" ]; then
 "$ROOT/dinghy/tools/get_toolchain.sh" "$HOME/.jieli"
fi
"$HOME/.jieli/toolchain/pi32v2/bin/clang" --version
echo "Bootstrap PASS. No firmware built or written."
