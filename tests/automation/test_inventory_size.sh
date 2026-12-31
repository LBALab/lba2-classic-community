#!/usr/bin/env bash
# The inventory and the behaviour menu grow with the screen (UiScale, SOURCES/INVENT.CPP and
# SOURCES/COMPORTE.CPP on SOURCES/UI_CANVAS.CPP).
#
# The inventory opened, its object explained in two pages, sent back and closed, by key; and the behaviour menu
# held open and let go. Of every step, a few frames:
#
#   1. At 640x480 each is the unscaled one.
#   2. The object's box and the hero's are 1.33 times as wide at 1280x720 and twice at 1920x1080.
#   3. The explanation has the same letters, enlarged; a page turned leaves nothing, and the last
#      one stays while the object goes back.
#   4. The inventory's outer corners show the scene outside their curve, not another box's.
#   5. The setting changed while it is open does nothing to it.
#   6. Closed, the frames are the unscaled run's, so none of it is left on the screen.
# Tier: medium
TESTNAME=inventory_size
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
        step "$d/open" "key lshift 4" 30
        step "$d/explained" "key f1 3" 230
        step "$d/page2" "key space 2" 60
        step "$d/back" "key space 2" 12
        step "$d/closed" "wait 60 polls
key escape 2" 40
        step "$d/hero" "key lctrl 60" 30
        step "$d/gone" "wait 60 polls" 30
        # the setting changed while the inventory is open waits for the next one
        [ "$2" = 0 ] || echo "wait 10"
        [ "$2" = 0 ] || step "$d/before" "key lshift 4" 30
        [ "$2" = 0 ] || step "$d/after" "gfx_ui_scale 0" 1
        [ "$2" = 0 ] || printf 'key escape 2\nwait 20 polls\n'
    } >"$d/keys.cfg"
    ctl --user-dir "$(engine_path "$d/user")" --language English --resolution "$1" --no-autosave \
        --fixed-dt 16 --load "$(engine_path "$d/s.LBA")" --exec-file "$(engine_path "$d/keys.cfg")" \
        --exec "hide rain" --tick 400 --exit >"$d/out" 2>"$d/err" </dev/null
    echo $? >"$d/rc"
}
for size in 640x480 1280x720 1920x1080; do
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
from collections import Counter

sys.path.insert(0, sys.argv[1])
from png_hash import decode

TMP = sys.argv[2]


def frames(run, step):
    d = "%s/%s/%s" % (TMP, run, step)
    got = [d + "/" + f for f in sorted(os.listdir(d))]
    assert got, "%s: no frames of %s" % (run, step)
    return got


class Rows:
    """A frame's rows, each cut into its pixels only when asked for."""

    def __init__(self, w, n, px):
        self.w, self.n, self.px, self.cut = w, n, px, {}

    def __getitem__(self, y):
        if y not in self.cut:
            at = y * self.w * self.n
            self.cut[y] = [self.px[i:i + 3] for i in range(at, at + self.w * self.n, self.n)]
        return self.cut[y]


LOADED = {}


def load(run, step):
    if (run, step) not in LOADED:
        w, h, n, px = decode(frames(run, step)[-1])
        LOADED[run, step] = w, h, Rows(w, n, px)
    return LOADED[run, step]


def same(run, other, step):
    a, b = frames(run, step), frames(other, step)
    assert len(a) == len(b), "%s and %s: %d frames of %s and %d" % (run, other, len(a), step, len(b))
    for p, q in zip(a, b):
        assert open(p, "rb").read() == open(q, "rb").read(), "%s and %s differ at %s of %s" % (
            run, other, os.path.basename(p), step)


for step in ("open", "explained", "page2", "back", "closed", "hero", "gone"):
    same("640x480-1", "640x480-0", step)
for size in ("1280x720", "1920x1080"):
    for step in ("closed", "gone"):
        same(size + "-1", size + "-0", step)


# Outside the curve of the inventory's corners is the scene, as the closed inventory's frame has it.
for size, scale in (("1280x720", 720 / 540.0), ("1920x1080", 2.0)):
    w, h, on = load(size + "-1", "open")
    _, _, off = load(size + "-1", "closed")
    left, right = int((w / scale - 640) / 2) + 8, int((w / scale - 640) / 2) + 631
    top, low = 38, 451  # INV_START_Y and INV_END_Y on the canvas
    for cx, cy in ((left, top), (right, top), (left, low), (right, low)):
        x, y = int((cx + 0.5) * scale), int((cy + 0.5) * scale)
        assert on[y][x] == off[y][x], "%s: the corner at %d,%d is %s, the scene %s" % (
            size, x, y, tuple(on[y][x]), tuple(off[y][x]))

# The selected box is the largest run of one colour in a row: its width.
def box(run, step):
    w, h, px = load(run, step)
    best = 0
    for y in range(0, h, 8):
        length = 0
        for p in px[y]:
            length = length + 1 if p == FILL else 0
            best = max(best, length)
    return best


# Its colour, from the unscaled explanation: what is just inside the box's top.
_, _, plain = load("640x480-0", "explained")
FILL = Counter(plain[24][290:320]).most_common(1)[0][0]


for size in ("1280x720", "1920x1080"):
    a, b = box(size + "-1", "before"), box(size + "-1", "after")
    assert a > 60 and a == b, "%s: the box goes from %d to %d wide as the setting changes" % (size, a, b)


# How many pixels of the letters' colour the explanation has, in the unscaled size's.
def ink(run, step):
    w, h, px = load(run, step)
    s = 1.0 if run.endswith("-0") else h / 540.0
    left, top = (w - 640 * s) / 2, (h - 480 * s) / 2
    x0, x1 = int(left + 25 * s), int(left + 610 * s)
    y0, y1 = int(top + 95 * s), int(top + 300 * s)
    return sum(1 for y in range(y0, y1) for p in px[y][x0:x1] if p == LETTER) / (s * s)


# Under its first line the second page is empty, so what differs there is the first page's letters.
_, _, turned = load("640x480-0", "page2")
LETTER = Counter(plain[y][x] for y in range(150, 300) for x in range(25, 610)
                 if plain[y][x] != turned[y][x] and sum(plain[y][x]) > 150).most_common(1)[0][0]

for size, scale in (("1280x720", 720 / 540.0), ("1920x1080", 2.0)):
    for step in ("explained", "hero"):
        plain, got = box(size + "-0", step), box(size + "-1", step)
        assert plain > 40, "%s %s: no selected box unscaled (%d)" % (size, step, plain)
        assert abs(got - plain * scale) <= 4, "%s %s: the box is %d wide, unscaled %d, want %.2f times" % (
            size, step, got, plain, scale)
    plain = ink("640x480-0", "explained")
    assert plain > 500, "no letters where they are looked for (%d)" % plain
    if scale == 2.0:  # between whole steps the edges of a letter are shades of it
        got = ink(size + "-1", "explained")
        assert abs(got - plain) < plain * 0.05, "%s: %d pixels of letters, unscaled %d" % (size, got, plain)
    got, last, back = [ink(size + "-1", step) for step in ("explained", "page2", "back")]
    assert last > 50, "%s: the second page has no letters" % size
    assert last < got * 0.5, "%s: the first page is still there under the second (%d, %d)" % (size, last, got)
    assert back > last * 0.7, "%s: the text is gone as the object goes back (%d of %d)" % (size, back, last)
EOF2
pass "the inventory and the behaviour menu are the original's at 640x480, 1.33 times at 1280x720 and twice at 1920x1080, and leave nothing behind"
