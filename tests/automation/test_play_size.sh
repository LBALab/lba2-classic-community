#!/usr/bin/env bash
# What play shows over the scene grows with the screen (UiScale, SOURCES/INCRUST.CPP), and so do a
# question's choices (SOURCES/GAMEMENU.CPP).
#
# In a shop whose script is made to do each when the console says so: a counter of money, words over
# somebody's head, the pause, a question with three choices and its cursor moved, an item found.
#
#   1. At 640x480 every frame is the unscaled one.
#   2. The counter and "Pause" are 1.33 times as high at 1280x720 and twice at 1920x1080, and so is
#      the item's box as wide.
#   3. At 1920x1080 the words and the choices take four times the pixels.
#   4. A choice the cursor has left is as the ones it was never on: nothing of the bar is left.
#   5. All of it over, the frames are the unscaled run's.
# Tier: medium
TESTNAME=play_size
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "python3 needed to make the scene and read the frames"
software_renderer
export LC_ALL=C
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
scenes=""
for f in "$LBA2_GAME_DIR"/[Ss][Cc][Ee][Nn][Ee].[Hh][Qq][Rr]; do [ -f "$f" ] && scenes="$f"; done
[ -n "$scenes" ] || skip "no SCENE.HQR in $LBA2_GAME_DIR"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# A second install, of links (copies on Windows, as in test_scene_asm.sh), with its own scenes.
install="$tmp/install"
mkdir -p "$install"
for f in "$LBA2_GAME_DIR"/*; do
    [ "$f" = "$scenes" ] || ln -s "$f" "$install/" 2>/dev/null
done
[ -n "$(ls -A "$install")" ] || skip "cannot link or copy the game data to a second folder"

# Twinsen's Life in the shop, from the part it stays in: one thing for each value of a variable.
python3 "$REPO/scripts/dev/scene_disasm.py" "$scenes" --cube 14 | tr -d '\r' | awk '
    function when(n, what) { printf "IF VAR_CUBE(70) == %d else P%d\nSET_VAR_CUBE var=70 value=0\n%s\nP%d:\n", n, n, what, n }
    { print }
    $1 == "==" { obj = $3 }
    obj == 0 && $0 == "L_0050:" {
        when(1, "ADD_GOLD_PIECES count=100")
        when(2, "GIVE_GOLD_PIECES count=4")
        when(3, "MESSAGE_OBJ obj=2 text=214")
        when(4, "ADD_CHOICE text=17\nADD_CHOICE text=16\nADD_CHOICE text=205\nASK_CHOICE_OBJ obj=2 text=995")
        when(5, "FOUND_OBJECT item=0")
    }' >"$tmp/cube14.txt"
[ "$(grep -c '^P[1-5]:' "$tmp/cube14.txt")" = 5 ] || skip "this data's shop is another one"
python3 "$REPO/scripts/dev/scene_asm.py" "$scenes" --cube 14 "$tmp/cube14.txt" -o "$install/SCENE.HQR" >"$tmp/asm.out" 2>&1 ||
    fail "the shop's script does not assemble: $(head -3 "$tmp/asm.out")"

# step <folder> <command> <polls to wait>
step() {
    mkdir -p "$1"
    printf '%s\nwait %d polls\nframedump %s\nwait 2 polls\nframedump off\n' "$2" "$3" "$(engine_path "$1")"
}
# run <size> <UiScale>
run() {
    local d="$tmp/$1-$2"
    mkdir -p "$d/user" "$d/pause"
    printf 'MenuSystem: 0\nUiScale: %d\n' "$2" >"$d/user/lba2.cfg"
    cp "$SAVE" "$d/s.LBA"
    {
        printf 'wait 10\ncube 14\nwait 60\nteleport actor 2\nvarcube 70 1\nwait 200\n'
        step "$d/before" "wait 1" 1
        step "$d/counter" "varcube 70 2" 8
        # Paused, no frame comes after the one that says so.
        printf 'framedump %s\nkey p 3\nwait 20 polls\nframedump off\nkey 8 2\nwait 220\n' "$(engine_path "$d/pause")"
        step "$d/words" "varcube 70 3" 20
        printf 'wait 180\n'
        step "$d/choices" "varcube 70 4" 180
        step "$d/moved" "key down 3" 30
        printf 'key return 3\nwait 200 polls\n'
        step "$d/found" "varcube 70 5" 40
        printf 'key escape 3\nwait 200 polls\n'
        step "$d/after" "wait 200" 1
        echo exit
    } >"$d/keys.cfg"
    ctl --game-dir "$install" --user-dir "$(engine_path "$d/user")" --language English --resolution "$1" \
        --no-autosave --fixed-dt 16 --load "$(engine_path "$d/s.LBA")" --exec-file "$(engine_path "$d/keys.cfg")" \
        --tick 3000 --exit >"$d/out" 2>"$d/err" </dev/null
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
import collections
import itertools
import os
import sys

sys.path.insert(0, sys.argv[1])
from png_hash import decode

TMP = sys.argv[2]
STEPS = ("before", "counter", "pause", "words", "choices", "moved", "found", "after")
SCALE = {"1280x720": 720 / 540.0, "1920x1080": 2.0}


def frames(run, step):
    d = "%s/%s/%s" % (TMP, run, step)
    return [d + "/" + f for f in sorted(os.listdir(d))]


cache = {}


def load(run, step):
    """The step's last frame, a list of rows of colours."""
    if (run, step) not in cache:
        w, h, n, px = decode(frames(run, step)[-1])
        flat = list(zip(px[0::n], px[1::n], px[2::n]))
        cache[run, step] = [flat[y * w:(y + 1) * w] for y in range(h)]
    return cache[run, step]


for step in STEPS:
    on, off = frames("640x480-1", step), frames("640x480-0", step)
    assert on and len(on) == len(off), "640x480 %s: %d frames and %d" % (step, len(on), len(off))
    for a, b in zip(on, off):
        assert open(a, "rb").read() == open(b, "rb").read(), "640x480: scaled and unscaled differ at %s" % step


def lit(run, step, x0, x1, y0, y1):
    """How many rows of a part of the frame, black in this room, have something."""
    px = load(run, step)
    w, h = len(px[0]), len(px)
    rows = [y for y in range(int(y0 * h), int(y1 * h)) if any(max(c) > 60 for c in px[y][int(x0 * w):int(x1 * w)])]
    assert rows, "%s: nothing shown at %s" % (run, step)
    return rows[-1] - rows[0] + 1


def box(run):
    """The width of the found item's box: the first long line of one bright colour, its top."""
    now = load(run, "found")
    for row in now[:len(now) // 2]:
        for colour, line in itertools.groupby(row):
            n = len(list(line))
            if n > 50 and max(colour) > 200:
                return n
    raise AssertionError("%s: no box over the found item" % run)


for size, scale in SCALE.items():
    for what, got in (("the counter", lambda r: lit(r, "counter", 0.025, 0.08, 0, 0.1)),
                      ("Pause", lambda r: lit(r, "pause", 0, 0.05, 0.9, 1)),
                      ("the item's box", box)):
        plain, high = got(size + "-0"), got(size + "-1")
        assert abs(high - plain * scale) <= 3, "%s: %s is %d, unscaled %d, want %.2f times" % (size, what, high, plain, scale)

big = "1920x1080"
for step, before in (("words", "before"), ("choices", "before")):
    was, off, on = (collections.Counter(c for row in load(big + r, s) for c in row)
                    for r, s in (("-0", before), ("-0", step), ("-1", step)))
    # The letters' colour is the one the unscaled run has most more of.
    colour = max((c for c in off if max(c) > 200), key=lambda c: off[c] - was[c])
    plain, more = off[colour] - was[colour], on[colour] - was[colour]
    assert plain > 100, "%s: no letters found" % step
    assert abs(more - 4 * plain) < 0.1 * 4 * plain, "%s: %d pixels of letters, unscaled %d, want 4 times" % (step, more, plain)


def blue(run, step, row):
    """Pixels of the cursor's bar in a choice's row, inside its frame."""
    px = load(run, step)
    w, h = len(px[0]), len(px)
    s = h / 540.0
    y = int((30 + 35 + 56 * row) * s)
    return sum(c[2] > c[0] + 40 for y in (y - int(20 * s), y + int(20 * s)) for c in px[y][int(w / 2 - 270 * s):int(w / 2 + 270 * s)])


for size in SCALE:
    run = size + "-1"
    bar = blue(run, "moved", 1)
    assert bar > 300, "%s: no bar on the second choice" % size
    assert blue(run, "choices", 0) > 300, "%s: no bar on the first choice" % size
    left = blue(run, "moved", 0)
    assert left < 20, "%s: %d pixels of the bar are left on the first choice" % (size, left)
    on, off = frames(run, "after"), frames(size + "-0", "after")
    for a, b in zip(on, off):
        assert open(a, "rb").read() == open(b, "rb").read(), "%s: something is left when all is over" % size
EOF2
pass "the original's at 640x480, 1.33 times at 1280x720 and twice at 1920x1080, and nothing left behind"
