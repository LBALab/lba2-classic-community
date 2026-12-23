#!/usr/bin/env bash
# A GPU renderer puts the polygons on the software's rows: the same outdoor scene, pixel by pixel.
#
# The software fillers take a row's span where a polygon's edges cross the row's own number; a GPU
# takes the row's middle, half a row further down, so it draws them that much lower
# (GPU_POLY_ROW_SHIFT). One outdoor frame (cube 42) is captured from each backend's window and
# compared with software's, in two places:
#   - the whole frame: the ground, the walls and the bodies are the same colour on the same pixel.
#     Half a row out, 64% of the pixels are; in place, 79%, and SAME_PCT sits between. The rest is
#     mostly the dither, whose pattern isn't the software's.
#   - the last row, which the fill under the map's edge covers when it lies half a row too high.
#
# A machine where a renderer gets no device skips that renderer; LBA2_REQUIRE_GPU=1 makes that a
# failure instead. Needs Pillow.
# Tier: medium
TESTNAME=gpu_polygon_rows
. "$(dirname "$0")/lib.sh"
# No display needed: see test_headless_gpu.sh.
have_display() { return 0; }
precheck
python3 -c "from PIL import Image" 2>/dev/null || skip "Pillow not installed (pip install Pillow)"
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Desert Island.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
# The renderer each run uses comes from its own lba2.cfg; this would override it.
unset LBA2_GPU_RENDERER

SAME_PCT=72
LAST_ROW_PCT=60

WORK="$(mktemp -d "${TMPDIR:-/tmp}/lba2-gpurows-XXXXXX")"
trap 'rm -rf "$WORK"; _lib_cleanup' EXIT

checked=""
for pair in software:0 opengl:1 sdl3gpu:2; do
    name=${pair%%:*}
    mkdir -p "$WORK/user-$name"
    # Texture smoothing off: the software has none.
    printf 'Renderer: %s\nGpuTexFilter: 0\n' "${pair#*:}" >"$WORK/user-$name/lba2.cfg"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless-gpu --no-autosave ${NO_PACE[@]+"${NO_PACE[@]}"} \
        --user-dir "$(engine_path "$WORK/user-$name")" --language English --resolution 640x480 --fixed-dt 16 \
        --load "$(engine_path "$SAVE")" --exec "skipmodals 1" --exec-at 5 "cube 42" --tick 120 \
        --screenshot "$(engine_path "$WORK/$name.png")" --exit >"$WORK/$name.log" 2>&1 \
        || skip "--headless-gpu does not run here: $(grep -m1 -iE 'headless-gpu|video|error' "$WORK/$name.log")"
    [ "$name" = software ] && continue
    if ! grep -q "renderer active: $name" "$WORK/$name.log"; then
        [ "${LBA2_REQUIRE_GPU:-}" = 1 ] && fail "$name did not start under --headless-gpu"
        continue
    fi
    grep -q "saved what the window showed" "$WORK/$name.log" \
        || fail "$name: the screenshot is not the window's: $(grep -m1 -i 'window capture\|Screenshot saved' "$WORK/$name.log")"
    got="$(python3 - "$WORK/software.png" "$WORK/$name.png" "$SAME_PCT" "$LAST_ROW_PCT" <<'PY'
import sys
from PIL import Image
a, b = (Image.open(p).convert("RGB") for p in sys.argv[1:3])
if a.size != b.size:
    sys.exit("sizes differ: %s and %s" % (a.size, b.size))
(w, h), pa, pb = a.size, a.load(), b.load()
same = 100.0 * sum(pa[x, y] == pb[x, y] for y in range(h) for x in range(w)) / (w * h)
last = 100.0 * sum(max(abs(i - j) for i, j in zip(pa[x, h - 1], pb[x, h - 1])) <= 8 for x in range(w)) / w
print("%.1f%% of the frame the same, %.0f%% of the last row alike" % (same, last))
sys.exit(same < float(sys.argv[3]) or last < float(sys.argv[4]))
PY
)" || fail "$name is off the software's rows: ${got:-no comparison} (wanted $SAME_PCT% and $LAST_ROW_PCT%)"
    checked="$checked $name: $got;"
done
[ -n "$checked" ] || skip "neither GPU renderer starts here"
pass "${checked# }"
