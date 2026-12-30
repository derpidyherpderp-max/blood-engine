#!/usr/bin/env bash
set -euo pipefail

export PATH="$HOME/.local/blood:$PATH"
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

EXPORT_DIR="/tmp/blood_m7_export"
HUB_QA_DIR="/tmp/blood_m7_hub_qa"
VR_DIR="/tmp/blood_m7_visual_regression"
PLUGIN_SO="/tmp/libblood_plugin_sample.so"
PLUGIN_SO_ABI="/tmp/libblood_plugin_sample.so.state-abi.json"
PLUGIN_DYLIB="/tmp/blood_plugin_sample.dylib"
PLUGIN_DYLIB_ABI="/tmp/blood_plugin_sample.dylib.state-abi.json"
WIN_IR_PATH="/tmp/blood_m7_win_ir"
HUB_WIN_IR_PATH="/tmp/blood_m7_hub_win_ir"
MAC_IR_PATH="/tmp/blood_m7_mac_ir"
WASM_IR_PATH="/tmp/blood_m7_wasm_ir"

echo "=== [1/7] blood check --all-errors (all 25 packages) ==="
blood check --all-errors

echo "=== [2/7] blood lint ==="
blood lint

echo "=== [3/7] blood test (VM & release + --seeds 256) ==="
blood test --engine vm --skip-tag native
blood test --seeds 256 --engine vm --skip-tag native
blood test --release --skip-tag vm
blood test --seeds 256 --release --skip-tag vm

echo "=== [4/7] Regenerate ABI headers (blood_abi_gen.main) ==="
blood run blood_abi_gen.main

echo "=== [5/7] Build Linux backend, strict C11/C++17 header checks, and hot-reload plugin artifacts ==="
./native/build_linux.sh
clang -std=c11 -Wall -Wextra -Werror -pedantic -x c -fsyntax-only native/blood_engine_abi.h
clang++ -std=c++17 -Wall -Wextra -Werror -pedantic -x c++ -fsyntax-only native/blood_engine_abi.h
mkdir -p packages/editor/vendor/lib
cp native/liblinux_backend.a packages/editor/vendor/lib/liblinux_backend.a

rm -f "$PLUGIN_SO" "$PLUGIN_SO_ABI" "$PLUGIN_DYLIB" "$PLUGIN_DYLIB_ABI"
blood build blood_plugin_sample --emit cdylib --state-type blood_plugin_sample.PluginState -o "$PLUGIN_SO"
blood build blood_plugin_sample.hot_tick --dev --emit dylib --state-type blood_plugin_sample.PluginState -o "$PLUGIN_DYLIB"
test -s "$PLUGIN_SO"
test -s "$PLUGIN_SO_ABI"
test -s "$PLUGIN_DYLIB"
test -s "$PLUGIN_DYLIB_ABI"
python3 - "$PLUGIN_SO_ABI" "$PLUGIN_DYLIB_ABI" <<'PY'
import json
import sys

with open(sys.argv[1], "r", encoding="utf-8") as f:
    so_abi = json.load(f)
with open(sys.argv[2], "r", encoding="utf-8") as f:
    dy_abi = json.load(f)

expected_schema = "blood.hot_state_abi.v3"
if so_abi.get("schema") != expected_schema or dy_abi.get("schema") != expected_schema:
    raise SystemExit(f"FAIL: unexpected state-abi schema: so={so_abi} dylib={dy_abi}")
if not so_abi.get("hash") or so_abi.get("hash") != dy_abi.get("hash"):
    raise SystemExit(f"FAIL: state-abi hash mismatch: so={so_abi} dylib={dy_abi}")
print(f"STATE_ABI_OK schema={so_abi['schema']} hash={so_abi['hash']}")
PY

echo "=== [6/7] M7 v1.0 QA suites, Blood Hub QA, 9-Case Visual Regression & Offline Docs Validation ==="
rm -rf "$EXPORT_DIR" "$HUB_QA_DIR" "$VR_DIR"

PICK_OUT="$(blood run blood_editor.main --release -- --pick-test)"
echo "$PICK_OUT"
echo "$PICK_OUT" | grep -q '^PICK_OK '

SMOKE_OUT="$(blood run blood_editor.main --release -- --smoke-test)"
echo "$SMOKE_OUT"
echo "$SMOKE_OUT" | grep -q '^SMOKE_OK$'

AUDIO_OUT="$(blood run blood_editor.main --release -- --audio-qa)"
echo "$AUDIO_OUT"
echo "$AUDIO_OUT" | grep -q '^AUDIO_QA_OK '

PLUGIN_OUT="$(blood run blood_editor.main --release -- --plugin-test "$PLUGIN_SO" "$PLUGIN_SO_ABI")"
echo "$PLUGIN_OUT"
echo "$PLUGIN_OUT" | grep -q '^PLUGIN_OK '

WORLD_OUT="$(blood run blood_editor.main --release -- --world-qa)"
echo "$WORLD_OUT"
echo "$WORLD_OUT" | grep -q '^WORLD_QA_OK '

PAK_EXPORT_OUT="$(blood run blood_editor.main --release -- --pak-export-qa "$EXPORT_DIR")"
echo "$PAK_EXPORT_OUT"
echo "$PAK_EXPORT_OUT" | grep -q '^PAK_EXPORT_QA_OK '

NET_OUT="$(blood run blood_editor.main --release -- --net-qa)"
echo "$NET_OUT"
echo "$NET_OUT" | grep -q '^NET_QA_OK '

RUNTIME_OUT="$(blood run blood_runtime.main --release -- --pak "$EXPORT_DIR/linux/game.bpak" --frames 10)"
echo "$RUNTIME_OUT"
echo "$RUNTIME_OUT" | grep -q '^RUNTIME_PAK_OK '

HUB_OUT="$(blood run blood_hub.main --release -- --hub-qa "$HUB_QA_DIR")"
echo "$HUB_OUT"
echo "$HUB_OUT" | grep -q '^HUB_QA_OK '

VR_OUT="$(./scripts/visual_regression.sh "$VR_DIR")"
echo "$VR_OUT"
echo "$VR_OUT" | grep -q '^VISUAL_REGRESSION_OK cases=9/9'

test -s docs/index.html
python3 - docs/index.html <<'PY'
import re
import sys

path = sys.argv[1]
with open(path, "r", encoding="utf-8") as f:
    html = f.read()

if len(html.strip()) < 1000:
    raise SystemExit(f"FAIL: {path} unexpectedly small ({len(html)} bytes)")

checks = [
    ("external <script src>", re.compile(r"<script\b[^>]*\bsrc\s*=\s*['\"]?\s*https?://", re.I)),
    ("external <link href>", re.compile(r"<link\b[^>]*\bhref\s*=\s*['\"]?\s*https?://", re.I)),
    ("external @import", re.compile(r"@import\s+(?:url\s*\(\s*)?['\"]?\s*https?://", re.I)),
]
for label, pat in checks:
    m = pat.search(html)
    if m:
        raise SystemExit(f"FAIL: {path} contains forbidden {label}: {m.group(0)}")

print(f"OFFLINE_DOCS_OK path={path} bytes={len(html)}")
PY

echo "=== [7/7] 4-Binary / 3-Platform LLVM IR Matrix (Win11 Editor+Hub, macOS arm64, Wasm32 WebGPU) ==="
rm -rf "$WIN_IR_PATH" "${WIN_IR_PATH}.ll" "$HUB_WIN_IR_PATH" "${HUB_WIN_IR_PATH}.ll" "$MAC_IR_PATH" "${MAC_IR_PATH}.ll" "$WASM_IR_PATH" "${WASM_IR_PATH}.ll"

blood build blood_editor.main --emit ir --target x86_64-pc-windows-msvc -o "$WIN_IR_PATH"
test -s "$WIN_IR_PATH/MANIFEST.txt"
ls -lh "$WIN_IR_PATH/MANIFEST.txt"
ls -1 "$WIN_IR_PATH" | wc -l | awk '{print "Windows x64 Editor IR files:", $1}'

blood build blood_hub.main --emit ir --target x86_64-pc-windows-msvc -o "$HUB_WIN_IR_PATH"
test -s "$HUB_WIN_IR_PATH/MANIFEST.txt"
ls -lh "$HUB_WIN_IR_PATH/MANIFEST.txt"
ls -1 "$HUB_WIN_IR_PATH" | wc -l | awk '{print "Windows x64 Hub IR files:", $1}'

blood build blood_runtime.main --emit ir --target aarch64-apple-darwin -o "$MAC_IR_PATH"
test -s "$MAC_IR_PATH/MANIFEST.txt"
ls -lh "$MAC_IR_PATH/MANIFEST.txt"
ls -1 "$MAC_IR_PATH" | wc -l | awk '{print "macOS arm64 Runtime IR files:", $1}'

blood build blood_runtime.wasm_main --emit ir --target wasm32-unknown-unknown -o "$WASM_IR_PATH"
test -s "$WASM_IR_PATH/MANIFEST.txt"
ls -lh "$WASM_IR_PATH/MANIFEST.txt"
ls -1 "$WASM_IR_PATH" | wc -l | awk '{print "Wasm32 WebGPU Runtime IR files:", $1}'

echo "=== ALL 7 MILESTONE 7 (v1.0) AUDIT GATES PASSED ==="
