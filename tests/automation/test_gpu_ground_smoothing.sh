#!/usr/bin/env bash
# Texture smoothing takes nothing from outside a ground triangle's own piece of the texture (#960).
#
# The ground's triangles are halves of squares in the texture, and what lies past one is another
# cell's picture or a row left dark. Smoothed in, that drew near-black pixels at the corners of the
# Desert's cells (cube 65), three of them in the plain sand round the signpost. The same frame is
# captured from each GPU backend's window with texture smoothing off and on, and in that patch of
# sand no pixel may come out less than half as bright for the smoothing: the sand has no texel that
# dark, so one that does was read from somewhere else.
#
# A machine where a renderer gets no device skips that renderer; LBA2_REQUIRE_GPU=1 makes that a
# failure instead. Needs Pillow.
# Tier: medium
TESTNAME=gpu_ground_smoothing
. "$(dirname "$0")/lib.sh"
# No display needed: see test_headless_gpu.sh.
have_display() { return 0; }
precheck
python3 -c "from PIL import Image" 2>/dev/null || skip "Pillow not installed (pip install Pillow)"
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Desert Island.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
# The renderer each run uses comes from its own lba2.cfg; this would override it.
unset LBA2_GPU_RENDERER

SAND="340 200 440 265" # left, top, right, bottom

WORK="$(mktemp -d "${TMPDIR:-/tmp}/lba2-gpuground-XXXXXX")"
trap 'rm -rf "$WORK"; _lib_cleanup' EXIT

checked=""
for pair in opengl:1 sdl3gpu:2; do
    name=${pair%%:*}
    for smooth in 0 1; do
        run="$WORK/$name-$smooth"
        mkdir -p "$run"
        printf 'Renderer: %s\nGpuTexFilter: %s\n' "${pair#*:}" "$smooth" >"$run/lba2.cfg"
        timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless-gpu --no-autosave ${NO_PACE[@]+"${NO_PACE[@]}"} \
            --user-dir "$(engine_path "$run")" --language English --resolution 640x480 --fixed-dt 16 \
            --load "$(engine_path "$SAVE")" --exec "skipmodals 1; godmode 1" --exec-at 5 "cube 65" --tick 120 \
            --screenshot "$(engine_path "$run.png")" --exit >"$run.log" 2>&1 \
            || skip "--headless-gpu does not run here: $(grep -m1 -iE 'headless-gpu|video|error' "$run.log")"
        if ! grep -q "renderer active: $name" "$run.log"; then
            [ "${LBA2_REQUIRE_GPU:-}" = 1 ] && fail "$name did not start under --headless-gpu"
            continue 2
        fi
        grep -q "saved what the window showed" "$run.log" \
            || fail "$name: the screenshot is not the window's: $(grep -m1 -i 'window capture\|Screenshot saved' "$run.log")"
    done
    # shellcheck disable=SC2086 # SAND is four numbers
    got="$(python3 - "$WORK/$name-0.png" "$WORK/$name-1.png" $SAND <<'PY'
import sys
from PIL import Image
off, on = (Image.open(p).convert("L") for p in sys.argv[1:3])
left, top, right, bottom = map(int, sys.argv[3:7])
a, b = off.load(), on.load()
area = [(x, y) for y in range(top, bottom) for x in range(left, right)]
if min(a[p] for p in area) < 60 or all(a[p] == b[p] for p in area):
    sys.exit("the patch is not the plain sand, or smoothing changes nothing in it")
dark = [p for p in area if b[p] * 2 < a[p]]
print("%d dark pixels %s" % (len(dark), dark[:6]))
sys.exit(len(dark) > 0)
PY
)" || fail "$name: smoothing the sand drew ${got:-nothing to compare}"
    checked="$checked $name"
done
[ -n "$checked" ] || skip "no GPU renderer started here, so there is nothing to compare"
pass "smoothing keeps the Desert's sand its own colour on$checked"
