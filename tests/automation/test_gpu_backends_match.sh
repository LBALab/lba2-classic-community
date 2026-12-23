#!/usr/bin/env bash
# OpenGL and SDL3 GPU draw the same outdoor scene: their shaders are written twice, and must agree.
#
# The two backends turn the same polygon batches into pixels with one shader written once in each
# dialect, so a rule that lands in one and not in the other shows here and nowhere else. A plain
# frame of the Desert (cube 65), where most of the ground and the hills are dithered Gouraud
# polygons, is captured from each backend's window and compared pixel by pixel.
#
# SAME_PCT leaves room for what two drivers may round apart (an edge through a pixel's centre, a
# texel's boundary), a few pixels in ten thousand on one card. The dither pattern upside down in
# one of them costs a sixth of the picture.
#
# A machine where a renderer gets no device skips; LBA2_REQUIRE_GPU=1 makes that a failure
# instead. Needs Pillow.
# Tier: medium
TESTNAME=gpu_backends_match
. "$(dirname "$0")/lib.sh"
# No display needed: see test_headless_gpu.sh.
have_display() { return 0; }
precheck
python3 -c "from PIL import Image" 2>/dev/null || skip "Pillow not installed (pip install Pillow)"
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Desert Island.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
# The renderer each run uses comes from its own lba2.cfg; this would override it.
unset LBA2_GPU_RENDERER

SAME_PCT=97

WORK="$(mktemp -d "${TMPDIR:-/tmp}/lba2-gpumatch-XXXXXX")"
trap 'rm -rf "$WORK"; _lib_cleanup' EXIT

for pair in opengl:1 sdl3gpu:2; do
    name=${pair%%:*}
    mkdir -p "$WORK/user-$name"
    # Texture smoothing off: each pixel is one texel's colour, so a difference is a whole step.
    printf 'Renderer: %s\nGpuTexFilter: 0\n' "${pair#*:}" >"$WORK/user-$name/lba2.cfg"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless-gpu --no-autosave ${NO_PACE[@]+"${NO_PACE[@]}"} \
        --user-dir "$(engine_path "$WORK/user-$name")" --language English --resolution 640x480 --fixed-dt 16 \
        --load "$(engine_path "$SAVE")" --exec "skipmodals 1" --exec-at 5 "cube 65" --tick 120 \
        --screenshot "$(engine_path "$WORK/$name.png")" --exit >"$WORK/$name.log" 2>&1 \
        || skip "--headless-gpu does not run here: $(grep -m1 -iE 'headless-gpu|video|error' "$WORK/$name.log")"
    if ! grep -q "renderer active: $name" "$WORK/$name.log"; then
        [ "${LBA2_REQUIRE_GPU:-}" = 1 ] && fail "$name did not start under --headless-gpu"
        skip "$name did not start here, so there is nothing to compare"
    fi
    grep -q "saved what the window showed" "$WORK/$name.log" \
        || fail "$name: the screenshot is not the window's: $(grep -m1 -i 'window capture\|Screenshot saved' "$WORK/$name.log")"
done

got="$(python3 - "$WORK/opengl.png" "$WORK/sdl3gpu.png" "$SAME_PCT" <<'PY'
import sys
from PIL import Image
a, b = (Image.open(p).convert("RGB") for p in sys.argv[1:3])
if a.size != b.size:
    sys.exit("sizes differ: %s and %s" % (a.size, b.size))
pa, pb, n = a.load(), b.load(), a.size[0] * a.size[1]
same = 100.0 * sum(pa[x, y] == pb[x, y] for y in range(a.size[1]) for x in range(a.size[0])) / n
if len(a.getcolors(1 << 24)) < 32:
    sys.exit("the picture is blank")
print("%.2f%% of the pixels are the same" % same)
sys.exit(same < float(sys.argv[3]))
PY
)" || fail "OpenGL and SDL3 GPU drew the Desert differently: ${got:-no comparison} (wanted $SAME_PCT%)"
pass "$got"
