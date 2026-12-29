#!/usr/bin/env bash
set -euo pipefail

export PATH="$HOME/.local/blood:$PATH"
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

SCREENSHOT_PATH="${1:-/tmp/blood_m1_studio.png}"
WIN_IR_PATH="/tmp/blood_m1_win_ir"

echo "=== [1/7] blood check --all-errors ==="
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

echo "=== [5/7] Build Linux backend & strict C11/C++17 header checks ==="
./native/build_linux.sh
clang -std=c11 -Wall -Wextra -Werror -pedantic -x c -fsyntax-only native/blood_engine_abi.h
clang++ -std=c++17 -Wall -Wextra -Werror -pedantic -x c++ -fsyntax-only native/blood_engine_abi.h
mkdir -p packages/editor/vendor/lib
cp native/liblinux_backend.a packages/editor/vendor/lib/liblinux_backend.a

echo "=== [6/7] Headless PBR screenshot, pick test, smoke test & pixel verification ==="
rm -f "$SCREENSHOT_PATH"
blood run blood_editor.main --release -- --headless-screenshot "$SCREENSHOT_PATH"
PICK_OUT="$(blood run blood_editor.main --release -- --pick-test)"
echo "$PICK_OUT"
echo "$PICK_OUT" | grep -q '^PICK_OK '
SMOKE_OUT="$(blood run blood_editor.main --release -- --smoke-test)"
echo "$SMOKE_OUT"
echo "$SMOKE_OUT" | grep -q '^SMOKE_OK$'
python3 - "$SCREENSHOT_PATH" <<'PY'
import math
import struct
import sys
import zlib

path = sys.argv[1]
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
            raise SystemExit(f"FAIL: unsupported PNG header flags comp={comp} flt={flt} interlace={interlace}")
    elif ctype == b"IDAT":
        idat.extend(chunk)
    elif ctype == b"IEND":
        break

if width != 1280 or height != 720:
    raise SystemExit(f"FAIL: expected 1280x720, got {width}x{height}")
if bit_depth != 8 or color_type not in (2, 6):
    raise SystemExit(f"FAIL: expected 8-bit RGB/RGBA PNG, got bit_depth={bit_depth} color_type={color_type}")

bpp = 3 if color_type == 2 else 4
stride = width * bpp
raw = zlib.decompress(bytes(idat))
if len(raw) != (stride + 1) * height:
    raise SystemExit(f"FAIL: unexpected decompressed byte len {len(raw)}")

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
            raise SystemExit(f"FAIL: unknown PNG filter {flt}")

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
if mean_lum <= 5.0 or stddev_lum <= 10.0 or len(unique_colors) < 64:
    raise SystemExit("FAIL: screenshot failed M1 PBR dynamic-range / shading checks")
PY

echo "=== [7/7] Windows 11 target IR emission check ==="
rm -rf "$WIN_IR_PATH" "${WIN_IR_PATH}.ll"
blood build blood_editor.main --emit ir --target x86_64-pc-windows-msvc -o "$WIN_IR_PATH"
test -s "$WIN_IR_PATH/MANIFEST.txt"
ls -lh "$WIN_IR_PATH/MANIFEST.txt"
ls -1 "$WIN_IR_PATH" | wc -l | awk '{print "Windows IR files:", $1}'

echo "=== ALL 7 MILESTONE 1 AUDIT GATES PASSED ==="
