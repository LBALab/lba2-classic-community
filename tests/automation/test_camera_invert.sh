#!/usr/bin/env bash
# Invert turns the Auto camera the other way: up and down, left and right, or both, for the mouse
# and for the stick apart.
#
# The same push, down and to the right, is given under each of the four, and the camera's pitch
# (camera.alpha) and turn (camera.add_beta) are read before and after it. An inverted axis has to
# move the other way and the other axis the same way as with nothing inverted; the other device's
# settings are inverted all along and must not count.
# Tier: small
TESTNAME=camera_invert
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "no python3 (needed to read the state)"
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Wannies fragment.LBA" # an exterior
[ -f "$SAVE" ] || skip "fixture missing: $SAVE"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

run() { # run <mouse|stick> <the push> <the other device>
    local x y
    {
        printf 'wait 40\ncam_follow 1\ndevices pad xbox\ncam_mouse_drag 0\ncam_glide 0\ncam_%s_invert 1\ncam_%s_invert_x 1\n' "$3" "$3"
        for y in 0 1; do
            for x in 0 1; do
                printf 'cam_%s_invert %s\ncam_%s_invert_x %s\n' "$1" "$y" "$1" "$x"
                printf 'dumpstate %s\n%s\nwait 12\ndumpstate %s\nwait 5\n' \
                    "$(engine_path "$tmp/$1$x$y.a")" "$2" "$(engine_path "$tmp/$1$x$y.b")"
            done
        done
    } >"$tmp/$1.cfg"
    ctl --fixed-dt 16 --load "$(engine_path "$SAVE")" --exec-file "$(engine_path "$tmp/$1.cfg")" --tick 200 --exit \
        >"$tmp/$1.out" 2>&1 || fail "$1: the run returned non-zero ($?)"
    python3 - "$tmp/$1" <<'PY' || fail "$1: the camera did not turn as its invert settings say"
import json, sys
def cam(name):
    c = json.load(open(name))["camera"]
    return c["add_beta"], c["alpha"]
def moved(x, y):
    a, b = cam("%s%d%d.a" % (sys.argv[1], x, y)), cam("%s%d%d.b" % (sys.argv[1], x, y))
    return (b[0] - a[0] + 2048) % 4096 - 2048, b[1] - a[1]
bad = 0
turn, tilt = moved(0, 0)
if not turn or not tilt:
    sys.exit("the push moved the camera by turn %d, tilt %d with nothing inverted" % (turn, tilt))
for y in 0, 1:
    for x in 0, 1:
        got = moved(x, y)
        if got[0] * turn * (-1 if x else 1) <= 0 or got[1] * tilt * (-1 if y else 1) <= 0:
            print("left/right inverted %d, up/down %d: turn %d, tilt %d (plain: %d, %d)" % (x, y, *got, turn, tilt), file=sys.stderr)
            bad = 1
sys.exit(bad)
PY
}
run stick "stick 32000 32000 8" mouse
run mouse "mouse 20 20 8" stick
pass "each axis of the mouse and of the stick inverts alone, and neither device's settings reach the other"
