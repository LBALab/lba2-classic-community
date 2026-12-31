#!/usr/bin/env bash
# The dialogue grows with the screen (UiScale, SOURCES/MESSAGE.CPP on SOURCES/UI_CANVAS.CPP).
#
# One text of three pages over a still picture, its pages turned by key, with every frame of it:
#
#   1. At 640x480 every frame is the unscaled one.
#   2. The last page's line of letters is 1.33 times as high at 1280x720 and twice at 1920x1080.
#   3. A page turned leaves nothing: under its one line the last page's box is the empty box.
#   4. A message by radio has its portrait at the box's right, enlarged with it.
#   5. The dialogue over, the frames are the unscaled run's, so none of it is left on the screen.
# Tier: medium
TESTNAME=dialog_size
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "python3 needed to read the frames"
software_renderer
export LC_ALL=C
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# run <size> <UiScale>: frames of each page as it waits, and of what follows its key.
run() {
    local d="$tmp/$1-$2" n
    mkdir -p "$d/user"
    printf 'MenuSystem: 0\nUiScale: %d\n' "$2" >"$d/user/lba2.cfg"
    cp "$SAVE" "$d/s.LBA"
    for n in 0 1 2; do
        mkdir -p "$d/page$n" "$d/turn$n"
        printf 'waitfor dialog\nframedump %s\nwait 3 polls\nframedump %s\nkey space 2\nwait 12 polls\nframedump off\n' \
            "$(engine_path "$d/page$n")" "$(engine_path "$d/turn$n")"
    done >"$d/keys.cfg"
    ctl --user-dir "$(engine_path "$d/user")" --language English --resolution "$1" --no-autosave \
        --fixed-dt 16 --load "$(engine_path "$d/s.LBA")" --exec-file "$(engine_path "$d/keys.cfg")" \
        --exec-at 5 "ui pcx-message 36 226 - normal" --tick 60 --exit >"$d/out" 2>"$d/err" </dev/null
    echo $? >"$d/rc"
}
# radio <size> <UiScale>: one capture of a message by radio (its text says it is one).
radio() {
    local d="$tmp/$1-$2-radio"
    mkdir -p "$d/user"
    printf 'MenuSystem: 0\nUiScale: %d\n' "$2" >"$d/user/lba2.cfg"
    cp "$SAVE" "$d/s.LBA"
    ctl --user-dir "$(engine_path "$d/user")" --language English --resolution "$1" --no-autosave \
        --fixed-dt 16 --load "$(engine_path "$d/s.LBA")" \
        --exec-at 30 "ui dialog 516 $(engine_path "$d/shot.png")" --tick 200 --exit >"$d/out" 2>"$d/err" </dev/null
    echo $? >"$d/rc"
}
for size in 640x480 1280x720 1920x1080; do
    run $size 0 &
    run $size 1 &
done
wait
radio 1280x720 0 &
radio 1280x720 1 &
radio 1920x1080 1 &
wait
for d in "$tmp"/*x*-*; do
    [ "$(cat "$d/rc")" = 0 ] || fail "$(basename "$d"): the run failed: $(tail -2 "$d/err")"
done

python3 - "$REPO/scripts/dev" "$tmp" >"$tmp/said" 2>&1 <<'EOF' || fail "$(cat "$tmp/said")"
import os
import sys

sys.path.insert(0, sys.argv[1])
from png_hash import decode

TMP = sys.argv[2]


def frames(run, part):
    d = "%s/%s/%s" % (TMP, run, part)
    return [d + "/" + f for f in sorted(os.listdir(d))]


def load(path):
    w, h, n, px = decode(path)
    return [px[y * w * n:(y + 1) * w * n] for y in range(h)], n


def same(a, b):
    return open(a, "rb").read() == open(b, "rb").read()


PARTS = [p + str(n) for n in range(3) for p in ("page", "turn")]
for part in PARTS:
    on, off = frames("640x480-1", part), frames("640x480-0", part)
    assert on and len(on) == len(off), "640x480 %s: %d frames and %d" % (part, len(on), len(off))
    for a, b in zip(on, off):
        assert same(a, b), "640x480: scaled and unscaled differ at %s of %s" % (os.path.basename(a), part)


def line(run):
    """The rows of the box where the last page differs from the empty box: its line of letters."""
    page, n = load(frames(run, "page2")[-1])
    empty, _ = load(frames(run, "turn0")[3])  # turned, and no letter yet
    w, h = len(page[0]) // n, len(page)
    size, on = run.split("-")
    scale = {"1280x720": 720 / 540.0, "1920x1080": 2.0}[size] if on == "1" else 1.0
    top = int(h - 138 * scale)
    side = (w - h * 4 // 3) // 2 + int(10 * scale)
    rows = [y for y in range(top + 2, h) if page[y][side * n:(w - side) * n] != empty[y][side * n:(w - side) * n]]
    assert rows, "%s: no letters on the last page" % run
    return rows[0], rows[-1], top, scale


# The portrait's middle, a pixel of the unscaled box at a time, from the box's top right corner.
def portrait(run):
    px, n = load("%s/%s-radio/shot.png" % (TMP, run))
    w, h = len(px[0]) // n, len(px)
    scale = 1.0 if run.endswith("-0") else h / 540.0
    # Box_X1 is 9 from the right and Box_Y0 138 from the bottom, in the canvas's pixels.
    cw, ch = round(w / scale), round(h / scale)
    out = []
    for dy in range(20, 80):
        for dx in range(30, 80):
            x, y = int((cw - 9 - dx + 0.5) * scale), int((ch - 138 + dy + 0.5) * scale)
            out.append(px[y][x * n:x * n + 3])
    return out


plain = portrait("1280x720-0")
assert len(set(plain)) > 40, "unscaled: no portrait where it is looked for"
for size in ("1280x720", "1920x1080"):
    got = portrait(size + "-1")
    near = sum(max(abs(a - b) for a, b in zip(p, q)) <= 24 for p, q in zip(plain, got))
    assert near > len(plain) * 0.8, "%s: %d of the portrait's %d pixels are as unscaled" % (size, near, len(plain))

for size in ("1280x720", "1920x1080"):
    first, last, _, _ = line(size + "-0")
    plain = last - first + 1
    first, last, top, scale = line(size + "-1")
    high = last - first + 1
    assert abs(high - plain * scale) <= 2, "%s: the line is %d rows, unscaled %d, want %.2f times" % (size, high, plain, scale)
    assert last < top + 52 * scale, "%s: something is left under the last page's line, down to row %d" % (size, last)
    on, off = frames(size + "-1", "turn2"), frames(size + "-0", "turn2")
    assert len(on) == len(off), "%s: %d frames after the last key and %d unscaled" % (size, len(on), len(off))
    after = len(on) * 2 // 3
    for a, b in zip(on[-after:], off[-after:]):
        assert same(a, b), "%s: %s after the dialogue is not the unscaled run's" % (size, os.path.basename(a))
EOF
pass "the text is the original's at 640x480, 1.33 times at 1280x720 and twice at 1920x1080, and leaves nothing behind"
