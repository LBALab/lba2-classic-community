#!/usr/bin/env bash
# The holomap grows with the screen (UiScale, SOURCES/HOLOGLOB.CPP and SOURCES/HOLOPLAN.CPP on
# SOURCES/UI_CANVAS.CPP).
#
# Opened by key, an island's map opened from the globe and left, and the holomap closed. Of every
# step, a few frames:
#
#   1. At 640x480 each is the unscaled one.
#   2. The globe and the island's map are 1.33 times as wide at 1280x720, 1.6 times at 1024x768 and
#      twice at 1920x1080.
#   3. The name's strip is whole when the globe is back: what it was before the map.
#   4. Closed, the frames are the unscaled run's, so none of it is left on the screen.
# Tier: medium
TESTNAME=holomap_size
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "python3 needed to read the frames"
software_renderer
export LC_ALL=C
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# step <folder> <command> <polls to wait>
step() {
    mkdir -p "$1"
    printf '%s\nwait %d polls\nframedump %s\nwait 2 polls\nframedump off\n' "$2" "$3" "$(engine_path "$1")"
}
# run <size> <UiScale>
run() {
    local d="$tmp/$1-$2"
    mkdir -p "$d/user"
    printf 'MenuSystem: 0\nUiScale: %d\n' "$2" >"$d/user/lba2.cfg"
    cp "$SAVE" "$d/s.LBA"
    {
        echo "wait 10"
        step "$d/globe" "key h 3" 80
        step "$d/map" "key space 3" 170
        step "$d/back" "key space 3" 80
        step "$d/closed" "key escape 3" 60
    } >"$d/keys.cfg"
    ctl --user-dir "$(engine_path "$d/user")" --language English --resolution "$1" --no-autosave \
        --fixed-dt 16 --load "$(engine_path "$d/s.LBA")" --exec-file "$(engine_path "$d/keys.cfg")" \
        --exec "hide rain" --tick 200 --exit >"$d/out" 2>"$d/err" </dev/null
    echo $? >"$d/rc"
}
for size in 640x480 1024x768 1280x720 1920x1080; do
    run $size 0 &
    run $size 1 &
done
wait
for d in "$tmp"/*x*-*; do
    [ "$(cat "$d/rc")" = 0 ] || fail "$(basename "$d"): the run failed: $(tail -2 "$d/err")"
done

python3 - "$REPO/scripts/dev" "$tmp" >"$tmp/said" 2>&1 <<'EOF2' || fail "$(cat "$tmp/said")"
import os
import sys

sys.path.insert(0, sys.argv[1])
from png_hash import decode

TMP = sys.argv[2]


def frames(run, step):
    d = "%s/%s/%s" % (TMP, run, step)
    got = [d + "/" + f for f in sorted(os.listdir(d))]
    assert got, "%s: no frames of %s" % (run, step)
    return got


def same(run, other, step):
    a, b = frames(run, step), frames(other, step)
    assert len(a) == len(b), "%s and %s: %d frames of %s and %d" % (run, other, len(a), step, len(b))
    for p, q in zip(a, b):
        assert open(p, "rb").read() == open(q, "rb").read(), "%s and %s differ at %s of %s" % (
            run, other, os.path.basename(p), step)


for step in ("globe", "map", "back", "closed"):
    same("640x480-1", "640x480-0", step)


LOADED = {}


def row(run, step, y):
    """A row of the frame as bytes, and how many a pixel takes."""
    if (run, step) not in LOADED:
        LOADED[run, step] = decode(frames(run, step)[-1])
    w, h, n, px = LOADED[run, step]
    return px[y * w * n:(y + 1) * w * n], n


def wide(run, step, y):
    """How much of that row is not the black round the globe or the map."""
    px, n = row(run, step, y)
    lit = [i for i in range(len(px) // n) if any(px[i * n:i * n + 3])]
    return lit[-1] - lit[0] + 1 if lit else 0


SCALES = (("1024x768", 1.6), ("1280x720", 720 / 540.0), ("1920x1080", 2.0))
for size, scale in SCALES:
    h = int(size.split("x")[1])
    same(size + "-1", size + "-0", "closed")
    # The middle of the globe, by its widest row, and of the map. Unscaled at that size, so that
    # both are drawn from the same centre.
    for step in ("globe", "map"):
        rows = [h * k // 40 for k in range(14, 27)]
        plain = max(wide(size + "-0", step, r) for r in rows)
        got = max(wide(size + "-1", step, r) for r in rows)
        assert plain > 200, "%s: no %s unscaled (%d)" % (size, step, plain)
        assert abs(got - plain * scale) <= 6 * scale, "%s: the %s is %d wide, unscaled %d, want %.2f times" % (
            size, step, got, plain, scale)

    # The strip: every row from its frame's top to the bottom of the screen.
    canvas = 540.0 if scale != 1.6 else 480.0
    strip = range(int((canvas - 56) * h / canvas), h)
    assert wide(size + "-1", "globe", strip[len(strip) // 2]) > 0, "%s: no strip" % size
    bad = [y for y in strip if row(size + "-1", "globe", y) != row(size + "-1", "back", y)]
    assert not bad, "%s: %d rows of the strip are not back after the map" % (size, len(bad))
EOF2
pass "the holomap is the original's at 640x480, 1.33 times at 1280x720 and twice at 1920x1080, and leaves nothing behind"
