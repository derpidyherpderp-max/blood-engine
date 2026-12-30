#!/usr/bin/env bash
set -euo pipefail

export PATH="$HOME/.local/blood:$PATH"
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

SHOT_CODEV_WORLD="/tmp/blood_m6_codev_world.png"
SHOT_NET_LAB="/tmp/blood_m6_net_lab.png"
SHOT_QUICK_GUIDE="/tmp/blood_m6_quick_guide.png"
EXPORT_DIR="/tmp/blood_m5_export"
PLUGIN_SO="/tmp/libblood_plugin_sample.so"
PLUGIN_SO_ABI="/tmp/libblood_plugin_sample.so.state-abi.json"
PLUGIN_DYLIB="/tmp/blood_plugin_sample.dylib"
PLUGIN_DYLIB_ABI="/tmp/blood_plugin_sample.dylib.state-abi.json"
WIN_IR_PATH="/tmp/blood_m6_win_ir"
MAC_IR_PATH="/tmp/blood_m6_mac_ir"
WASM_IR_PATH="/tmp/blood_m6_wasm_ir"

echo "=== [1/7] blood check --all-errors (all 22 packages) ==="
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

echo "=== [6/7] Headless M6 screenshots, QA suites, standalone runtime & pixel checks ==="
rm -f "$SHOT_CODEV_WORLD" "$SHOT_NET_LAB" "$SHOT_QUICK_GUIDE"
rm -rf "$EXPORT_DIR"
blood run blood_editor.main --release -- --headless-screenshot "$SHOT_CODEV_WORLD" --mode world --render-path deferred --shading lit --frames 6
blood run blood_editor.main --release -- --headless-screenshot "$SHOT_NET_LAB" --mode world --render-path deferred --shading lit --net-overlay --frames 12
blood run blood_editor.main --release -- --headless-screenshot "$SHOT_QUICK_GUIDE" --mode world --render-path deferred --shading lit --quick-guide --frames 4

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

python3 - "$SHOT_CODEV_WORLD" "$SHOT_NET_LAB" "$SHOT_QUICK_GUIDE" <<'PY'
import math
import struct
import sys
import zlib

def paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c

def check_png(path: str, min_mean: float, min_stddev: float, min_unique: int) -> None:
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < 33 or data[:8] != b"\x89PNG\r\n\x1a\n":
        raise SystemExit(f"FAIL: {path} is not a valid PNG file")

    pos = 8
    width = height = bit_depth = color_type = None
    idat = bytearray()
    while pos + 8 <= len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        ctype = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            width, height, bit_depth, color_type, comp, flt, interlace = struct.unpack(">IIBBBBB", chunk)
            if comp != 0 or flt != 0 or interlace != 0:
                raise SystemExit(f"FAIL: unsupported PNG flags in {path}: comp={comp} flt={flt} interlace={interlace}")
        elif ctype == b"IDAT":
            idat.extend(chunk)
        elif ctype == b"IEND":
            break

    if width != 1280 or height != 720:
        raise SystemExit(f"FAIL: {path} expected 1280x720, got {width}x{height}")
    if bit_depth != 8 or color_type not in (2, 6):
        raise SystemExit(f"FAIL: {path} expected 8-bit RGB/RGBA, got bit_depth={bit_depth} color_type={color_type}")

    bpp = 3 if color_type == 2 else 4
    stride = width * bpp
    raw = zlib.decompress(bytes(idat))
    if len(raw) != (stride + 1) * height:
        raise SystemExit(f"FAIL: {path} unexpected decompressed byte len {len(raw)}")

    recon = bytearray(stride * height)
    for y in range(height):
        flt = raw[y * (stride + 1)]
        src = y * (stride + 1) + 1
        dst = y * stride
        prev = dst - stride
        for x in range(stride):
            val = raw[src + x]
            a = recon[dst + x - bpp] if x >= bpp else 0
            b = recon[prev + x] if y > 0 else 0
            c = recon[prev + x - bpp] if (y > 0 and x >= bpp) else 0
            if flt == 0:
                recon[dst + x] = val
            elif flt == 1:
                recon[dst + x] = (val + a) & 0xFF
            elif flt == 2:
                recon[dst + x] = (val + b) & 0xFF
            elif flt == 3:
                recon[dst + x] = (val + ((a + b) >> 1)) & 0xFF
            elif flt == 4:
                recon[dst + x] = (val + paeth(a, b, c)) & 0xFF
            else:
                raise SystemExit(f"FAIL: {path} unknown PNG filter {flt}")

    sum_lum = 0.0
    sum_lum_sq = 0.0
    unique_colors = set()
    pixel_count = width * height
    for i in range(0, len(recon), bpp):
        r, g, b = recon[i], recon[i + 1], recon[i + 2]
        lum = 0.2126 * r + 0.7152 * g + 0.0722 * b
        sum_lum += lum
        sum_lum_sq += lum * lum
        if len(unique_colors) < 1024:
            unique_colors.add((r, g, b))

    mean_lum = sum_lum / pixel_count
    var_lum = max(0.0, (sum_lum_sq / pixel_count) - (mean_lum * mean_lum))
    stddev_lum = math.sqrt(var_lum)
    print(
        f"PNG OK: {path} ({len(data)} bytes) {width}x{height} color_type={color_type} "
        f"mean_lum={mean_lum:.2f} stddev_lum={stddev_lum:.2f} unique_rgb_capped={len(unique_colors)}"
    )
    if mean_lum <= min_mean or stddev_lum <= min_stddev or len(unique_colors) < min_unique:
        raise SystemExit(
            f"FAIL: {path} failed thresholds (mean>{min_mean}, stddev>{min_stddev}, unique>={min_unique})"
        )

check_png(sys.argv[1], 10.0, 10.0, 64)
check_png(sys.argv[2], 10.0, 10.0, 64)
check_png(sys.argv[3], 10.0, 10.0, 64)
PY

echo "=== [7/7] 3-Target LLVM IR Matrix (Win11 x64, macOS arm64, Wasm32 WebGPU) ==="
rm -rf "$WIN_IR_PATH" "${WIN_IR_PATH}.ll" "$MAC_IR_PATH" "${MAC_IR_PATH}.ll" "$WASM_IR_PATH" "${WASM_IR_PATH}.ll"
blood build blood_editor.main --emit ir --target x86_64-pc-windows-msvc -o "$WIN_IR_PATH"
test -s "$WIN_IR_PATH/MANIFEST.txt"
ls -lh "$WIN_IR_PATH/MANIFEST.txt"
ls -1 "$WIN_IR_PATH" | wc -l | awk '{print "Windows x64 IR files:", $1}'

blood build blood_runtime.main --emit ir --target aarch64-apple-darwin -o "$MAC_IR_PATH"
test -s "$MAC_IR_PATH/MANIFEST.txt"
ls -lh "$MAC_IR_PATH/MANIFEST.txt"
ls -1 "$MAC_IR_PATH" | wc -l | awk '{print "macOS arm64 IR files:", $1}'

blood build blood_runtime.wasm_main --emit ir --target wasm32-unknown-unknown -o "$WASM_IR_PATH"
test -s "$WASM_IR_PATH/MANIFEST.txt"
ls -lh "$WASM_IR_PATH/MANIFEST.txt"
ls -1 "$WASM_IR_PATH" | wc -l | awk '{print "Wasm32 WebGPU IR files:", $1}'

echo "=== ALL 7 MILESTONE 6 AUDIT GATES PASSED ==="
