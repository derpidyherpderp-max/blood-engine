#!/usr/bin/env bash
set -euo pipefail

export PATH="$HOME/.local/blood:$PATH"
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

OUT_DIR="${1:-target/visual-regression}"
mkdir -p "$OUT_DIR"

CASE_NAMES=(
    "01_blood_hub.png"
    "02_extensions_sdk.png"
    "03_starter_fps_arena.png"
    "04_starter_third_person.png"
    "05_starter_platformer_2d.png"
    "06_starter_top_down_rpg.png"
    "07_world_co_dev.png"
    "08_profiler_zero_alloc.png"
    "09_starter_blank.png"
)

for name in "${CASE_NAMES[@]}"; do
    rm -f "$OUT_DIR/$name"
done
rm -f "$OUT_DIR/report.json"

echo "=== Blood Engine v1.0 Visual Regression CI (9 Cases -> $OUT_DIR) ==="

blood run blood_editor.main --release -- --headless-screenshot "$OUT_DIR/01_blood_hub.png" --mode world --render-path deferred --shading lit --hub-overlay --frames 4
blood run blood_editor.main --release -- --headless-screenshot "$OUT_DIR/02_extensions_sdk.png" --mode world --render-path deferred --shading lit --extensions-overlay --frames 6
blood run blood_editor.main --release -- --headless-screenshot "$OUT_DIR/03_starter_fps_arena.png" --starter-kit fps --render-path deferred --shading lit --frames 6
blood run blood_editor.main --release -- --headless-screenshot "$OUT_DIR/04_starter_third_person.png" --starter-kit third_person --render-path deferred --shading lit --frames 6
blood run blood_editor.main --release -- --headless-screenshot "$OUT_DIR/05_starter_platformer_2d.png" --starter-kit platformer_2d --frames 6
blood run blood_editor.main --release -- --headless-screenshot "$OUT_DIR/06_starter_top_down_rpg.png" --starter-kit top_down_rpg --render-path deferred --shading lit --frames 6
blood run blood_editor.main --release -- --headless-screenshot "$OUT_DIR/07_world_co_dev.png" --mode world --render-path deferred --shading lit --net-overlay --frames 12
blood run blood_editor.main --release -- --headless-screenshot "$OUT_DIR/08_profiler_zero_alloc.png" --mode world --render-path deferred --shading lit --profiler-overlay --frames 24
blood run blood_editor.main --release -- --headless-screenshot "$OUT_DIR/09_starter_blank.png" --starter-kit blank --render-path deferred --shading lit --frames 4

python3 - "$OUT_DIR" "${CASE_NAMES[@]}" <<'PY'
import hashlib
import json
import math
import os
import struct
import sys
import zlib

out_dir = sys.argv[1]
case_names = sys.argv[2:]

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

def decode_and_analyze_png(path: str):
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < 33 or data[:8] != b"\x89PNG\r\n\x1a\n":
        raise SystemExit(f"FAIL: {path} is not a valid PNG file")

    sha256 = hashlib.sha256(data).hexdigest()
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
        if flt == 0:
            recon[dst:dst + stride] = raw[src:src + stride]
        elif flt == 1:
            for x in range(stride):
                a = recon[dst + x - bpp] if x >= bpp else 0
                recon[dst + x] = (raw[src + x] + a) & 0xFF
        elif flt == 2:
            for x in range(stride):
                b = recon[prev + x] if y > 0 else 0
                recon[dst + x] = (raw[src + x] + b) & 0xFF
        elif flt == 3:
            for x in range(stride):
                a = recon[dst + x - bpp] if x >= bpp else 0
                b = recon[prev + x] if y > 0 else 0
                recon[dst + x] = (raw[src + x] + ((a + b) >> 1)) & 0xFF
        elif flt == 4:
            for x in range(stride):
                a = recon[dst + x - bpp] if x >= bpp else 0
                b = recon[prev + x] if y > 0 else 0
                c = recon[prev + x - bpp] if (y > 0 and x >= bpp) else 0
                recon[dst + x] = (raw[src + x] + paeth(a, b, c)) & 0xFF
        else:
            raise SystemExit(f"FAIL: {path} unknown PNG filter {flt}")

    # 16x9 downsampled luma fingerprint (each tile is 80x80 pixels).
    grid_w, grid_h = 16, 9
    tile_w = width // grid_w
    tile_h = height // grid_h
    grid_sums = [0.0] * (grid_w * grid_h)
    tile_pixels = float(tile_w * tile_h)

    sum_lum = 0.0
    sum_lum_sq = 0.0
    unique_colors = set()
    pixel_count = width * height

    for y in range(height):
        gy = y // tile_h
        row_off = y * stride
        g_row = gy * grid_w
        for x in range(width):
            idx = row_off + x * bpp
            r = recon[idx]
            g = recon[idx + 1]
            b = recon[idx + 2]
            lum = 0.2126 * r + 0.7152 * g + 0.0722 * b
            sum_lum += lum
            sum_lum_sq += lum * lum
            grid_sums[g_row + (x // tile_w)] += lum
            if len(unique_colors) < 1024:
                unique_colors.add((r, g, b))

    mean_lum = sum_lum / pixel_count
    var_lum = max(0.0, (sum_lum_sq / pixel_count) - (mean_lum * mean_lum))
    stddev_lum = math.sqrt(var_lum)
    fingerprint = [round(v / tile_pixels, 3) for v in grid_sums]

    print(
        f"VR CASE OK: {os.path.basename(path)} ({len(data)} bytes) {width}x{height} "
        f"color_type={color_type} mean_lum={mean_lum:.2f} stddev_lum={stddev_lum:.2f} "
        f"unique_rgb_capped={len(unique_colors)} sha256={sha256[:12]}"
    )

    is_blank = (os.path.basename(path) == "09_starter_blank.png")
    min_stddev = 5.0 if is_blank else 10.0
    min_unique = 32 if is_blank else 64
    if mean_lum <= 10.0 or stddev_lum <= min_stddev or len(unique_colors) < min_unique:
        raise SystemExit(
            f"FAIL: {path} failed quality thresholds "
            f"(mean_lum={mean_lum:.2f}>10, stddev_lum={stddev_lum:.2f}>{min_stddev}, unique={len(unique_colors)}>={min_unique})"
        )

    return {
        "file": os.path.basename(path),
        "bytes": len(data),
        "width": width,
        "height": height,
        "color_type": color_type,
        "mean_lum": round(mean_lum, 3),
        "stddev_lum": round(stddev_lum, 3),
        "unique_rgb_capped": len(unique_colors),
        "sha256": sha256,
        "fingerprint_16x9": fingerprint,
    }

results = []
for name in case_names:
    results.append(decode_and_analyze_png(os.path.join(out_dir, name)))

min_pair_mean_diff = 1e9
min_pair_max_diff = 1e9
closest_pair = None
for i in range(len(results)):
    for j in range(i + 1, len(results)):
        a = results[i]
        b = results[j]
        if a["sha256"] == b["sha256"]:
            raise SystemExit(f"FAIL: duplicate PNG SHA-256 between {a['file']} and {b['file']}")
        fa = a["fingerprint_16x9"]
        fb = b["fingerprint_16x9"]
        diffs = [abs(x - y) for x, y in zip(fa, fb)]
        mean_diff = sum(diffs) / len(diffs)
        max_diff = max(diffs)
        if mean_diff < min_pair_mean_diff:
            min_pair_mean_diff = mean_diff
            min_pair_max_diff = max_diff
            closest_pair = (a["file"], b["file"])
        if mean_diff < 0.75 and max_diff < 6.0:
            raise SystemExit(
                f"FAIL: near-identical cases {a['file']} and {b['file']} "
                f"(mean_luma_diff={mean_diff:.3f}, max_cell_diff={max_diff:.3f})"
            )

report = {
    "cases_total": len(results),
    "cases_passed": len(results),
    "out_dir": out_dir,
    "closest_pair": list(closest_pair) if closest_pair else [],
    "min_pair_mean_luma_diff": round(min_pair_mean_diff, 3),
    "min_pair_max_cell_diff": round(min_pair_max_diff, 3),
    "cases": [
        {k: v for k, v in item.items() if k != "fingerprint_16x9"}
        for item in results
    ],
}

report_path = os.path.join(out_dir, "report.json")
with open(report_path, "w", encoding="utf-8") as f:
    json.dump(report, f, indent=2)
    f.write("\n")

print(
    f"DISTINCTNESS OK: closest={closest_pair[0]} vs {closest_pair[1]} "
    f"mean_luma_diff={min_pair_mean_diff:.2f} max_cell_diff={min_pair_max_diff:.2f}"
)
print(f"VISUAL_REGRESSION_OK cases={len(results)}/{len(results)} out={out_dir}")
PY
