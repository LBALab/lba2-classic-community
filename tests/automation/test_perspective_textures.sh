#!/usr/bin/env bash
# gfx_perspective corrects the outdoor models' textures in every renderer, and is 1997's picture when off.
#
# The Dome of the Slate from its corpus save, one frame at the same tick each time:
#   - `gfx_perspective 1` in the console and `PerspectiveTextures: 1` in lba2.cfg give the same
#     picture, and it is not the default's: over CHANGED_PCT of the pixels move.
#   - switched on and off again during play, the picture is the default's, to the pixel.
#   - OpenGL and SDL3 GPU follow the setting too, and the way software does: with it on, their
#     picture is nearer to software's with it on than to software's with it off.
#
# A machine where a renderer gets no device skips that renderer; LBA2_REQUIRE_GPU=1 makes that a
# failure instead. Needs Pillow.
# Tier: medium
TESTNAME=perspective_textures
. "$(dirname "$0")/lib.sh"
# No display needed: see test_headless_gpu.sh.
have_display() { return 0; }
precheck
python3 -c "from PIL import Image" 2>/dev/null || skip "Pillow not installed (pip install Pillow)"
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Dome of the Slate.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
# The renderer each run uses comes from its own lba2.cfg; this would override it.
unset LBA2_GPU_RENDERER

CHANGED_PCT=10

WORK="$(mktemp -d "${TMPDIR:-/tmp}/lba2-persptex-XXXXXX")"
trap 'rm -rf "$WORK"; _lib_cleanup' EXIT

# shot <name> <renderer> <cfg line, or empty> <console line, or empty> [more engine arguments]
shot() {
    local name=$1 renderer=$2 cfg=$3 exec=$4
    shift 4
    mkdir -p "$WORK/user-$name"
    # Texture smoothing off: the software has none.
    printf 'Renderer: %s\nGpuTexFilter: 0\n%s\n' "$renderer" "$cfg" >"$WORK/user-$name/lba2.cfg"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless-gpu --no-autosave ${NO_PACE[@]+"${NO_PACE[@]}"} \
        --user-dir "$(engine_path "$WORK/user-$name")" --language English --resolution 640x480 --fixed-dt 16 \
        --load "$(engine_path "$SAVE")" --exec "skipmodals 1${exec:+; $exec}" "$@" --tick 60 \
        --screenshot "$(engine_path "$WORK/$name.png")" --exit >"$WORK/$name.log" 2>&1
}

# differ <a> <b>: the share of the pixels that aren't the same, in percent
differ() {
    python3 - "$WORK/$1.png" "$WORK/$2.png" <<'PY'
import sys
from PIL import Image
a, b = (Image.open(p).convert("RGB") for p in sys.argv[1:3])
if a.size != b.size:
    sys.exit("sizes differ: %s and %s" % (a.size, b.size))
(w, h), pa, pb = a.size, a.load(), b.load()
print("%.3f" % (100.0 * sum(pa[x, y] != pb[x, y] for y in range(h) for x in range(w)) / (w * h)))
PY
}

# more <a> <b>: a > b, for numbers with decimals
more() { awk -v a="$1" -v b="$2" 'BEGIN { exit !(a > b) }'; }

shot off 0 "" "" \
    || skip "--headless-gpu does not run here: $(grep -m1 -iE 'headless-gpu|video|error' "$WORK/off.log")"
shot on 0 "" "gfx_perspective 1" || fail "the run with gfx_perspective 1 failed: $(tail -1 "$WORK/on.log")"
shot cfg 0 "PerspectiveTextures: 1" "" || fail "the run with PerspectiveTextures: 1 failed"
shot again 0 "" "gfx_perspective 1" --exec-at 30 "gfx_perspective 0" || fail "the run that switches back failed"

moved="$(differ off on)" || fail "no comparison: $moved"
more "$moved" "$CHANGED_PCT" || fail "gfx_perspective 1 changes $moved% of the frame (wanted over $CHANGED_PCT%)"
d="$(differ on cfg)"
[ "$d" = 0.000 ] || fail "PerspectiveTextures: 1 and gfx_perspective 1 differ on $d% of the frame"
d="$(differ off again)"
[ "$d" = 0.000 ] || fail "switched on and off again, $d% of the frame is not the default's"
checked="software: $moved% of the frame moves;"

for pair in opengl:1 sdl3gpu:2; do
    name=${pair%%:*}
    shot "$name" "${pair#*:}" "PerspectiveTextures: 1" "" || fail "$name: the run failed"
    if ! grep -q "renderer active: $name" "$WORK/$name.log"; then
        [ "${LBA2_REQUIRE_GPU:-}" = 1 ] && fail "$name did not start under --headless-gpu"
        continue
    fi
    grep -q "saved what the window showed" "$WORK/$name.log" \
        || fail "$name: the screenshot is not the window's: $(grep -m1 -i 'window capture\|Screenshot saved' "$WORK/$name.log")"
    to_on="$(differ on "$name")"
    to_off="$(differ off "$name")"
    more "$to_off" "$(awk -v a="$to_on" 'BEGIN { print a + 5 }')" \
        || fail "$name with the setting on is off software's picture by $to_on% with it on, $to_off% with it off"
    checked="$checked $name: $to_on% off software with it on, $to_off% with it off;"
done
pass "${checked%;}"
