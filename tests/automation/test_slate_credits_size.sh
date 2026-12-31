#!/usr/bin/env bash
# The magic slate (SOURCES/INVENT.CPP) and the end credits (SOURCES/CREDITS.CPP) grow with the
# screen (UiScale).
#
# In a shop whose script is made to note three pages on the slate: it is opened from the inventory
# and its pages turned back and forth. The credits are the console's `credits`, ended by a key.
#
#   1. At 640x480 every frame of both is the unscaled one, the pages' roll included.
#   2. At 1280x960 the slate, on each page, is the 640x480 one with each pixel twice as wide and
#      high, its arrows with it. At 1280x720, outdoors on OpenGL, where black in the frame would
#      show the scene, nothing of it shows at the slate's sides.
#   3. The credits' text takes four times the pixels there, and 1.78 times at 1280x720.
# Tier: big
TESTNAME=slate_credits_size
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

# A second install, of links, with its own scenes, as in test_play_size.sh.
install="$tmp/install"
mkdir -p "$install"
for f in "$LBA2_GAME_DIR"/*; do
    [ "$f" = "$scenes" ] || ln -s "$f" "$install/" 2>/dev/null
done
[ -n "$(ls -A "$install")" ] || skip "cannot link or copy the game data to a second folder"
python3 "$REPO/scripts/dev/scene_disasm.py" "$scenes" --cube 14 | tr -d '\r' | awk '
    { print }
    $1 == "==" { obj = $3 }
    obj == 0 && $0 == "L_0050:" {
        print "IF VAR_CUBE(70) == 1 else P1\nMEMO_ARDOISE num=5\nMEMO_ARDOISE num=9\nMEMO_ARDOISE num=7\nP1:"
    }' >"$tmp/cube14.txt"
grep -q '^P1:' "$tmp/cube14.txt" || skip "this data's shop is another one"
python3 "$REPO/scripts/dev/scene_asm.py" "$scenes" --cube 14 "$tmp/cube14.txt" -o "$install/SCENE.HQR" >"$tmp/asm.out" 2>&1 ||
    fail "the shop's script does not assemble: $(head -3 "$tmp/asm.out")"

# go <folder> <size> <UiScale> <game data> [<GPU renderer>]: the engine, on the folder's keys.cfg.
go() {
    mkdir -p "$1/user"
    printf 'MenuSystem: 0\nUiScale: %d\n' "$3" >"$1/user/lba2.cfg"
    cp "$SAVE" "$1/s.LBA"
    local how=(ctl)
    [ -z "${5:-}" ] || how=(env "LBA2_GPU_RENDERER=$5" timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless-gpu)
    "${how[@]}" --game-dir "$4" --user-dir "$(engine_path "$1/user")" --language English --resolution "$2" \
        --no-autosave --fixed-dt 16 --load "$(engine_path "$1/s.LBA")" --exec-file "$(engine_path "$1/keys.cfg")" \
        --tick 3000 --exit >"$1/out" 2>"$1/err" </dev/null
    echo $? >"$1/rc"
}
slate() { # <size> <UiScale> [<cube> on OpenGL]
    local d="$tmp/slate-$1-$2${3:+-gpu}" what key
    mkdir -p "$d"
    {
        printf 'wait 10\ncube 14\nwait 60\nteleport actor 2\nwait 60\nvargame 28 1\nvarcube 70 1\nwait 30\nvarcube 70 0\nwait 200\n'
        [ -z "${3:-}" ] || printf 'cube %d\nwait 200\n' "$3"
        printf 'key lshift 4\nwait 60 polls\nkey up 3\nwait 20 polls\n'
        for key in 1 2 3 4; do printf 'key right 3\nwait 20 polls\n'; done
        # A key held down skips the roll, so the arrows are pressed for one poll.
        for what in "open:return 3:200" "back:left 1:60000" "first:left 1:60000" "on:right 1:60000"; do
            key=${what#*:}
            mkdir -p "$d/${what%%:*}"
            printf 'framedump %s\nkey %s\nwait %d polls\nframedump off\n' \
                "$(engine_path "$d/${what%%:*}")" "${key%:*}" "${key#*:}"
        done
        printf 'key escape 3\nwait 150 polls\nexit\n'
    } >"$d/keys.cfg"
    go "$d" "$1" "$2" "$install" "${3:+opengl}"
}
credits() { # <size> <UiScale>
    local d="$tmp/credits-$1-$2"
    mkdir -p "$d/frames"
    printf 'wait 10\nframedump %s\nkey esc 2 330\ncredits 1\nframedump off\nexit\n' "$(engine_path "$d/frames")" >"$d/keys.cfg"
    go "$d" "$1" "$2" "$LBA2_GAME_DIR"
}
slate 640x480 0 &
slate 640x480 1 &
slate 1280x960 1 &
slate 1280x720 1 49 &
wait
for size in 640x480 1280x720 1280x960; do
    credits $size 0 &
    credits $size 1 &
done
wait
gpu="$tmp/slate-1280x720-1-gpu"
grep -q 'renderer active: opengl' "$gpu/out" "$gpu/err" "$gpu/user/adeline.log" 2>/dev/null || {
    [ "${LBA2_REQUIRE_GPU:-}" = 1 ] && fail "OpenGL did not start: $(tail -2 "$gpu/err")"
    rm -rf "$gpu" # none here: the rest is checked all the same
}
for d in "$tmp"/slate-* "$tmp"/credits-*; do
    [ "$(cat "$d/rc")" = 0 ] || fail "$(basename "$d"): the run failed: $(tail -2 "$d/err")"
done

python3 - "$REPO/scripts/dev" "$tmp" >"$tmp/said" 2>&1 <<'EOF2' || fail "$(cat "$tmp/said")"
import os
import sys

sys.path.insert(0, sys.argv[1])
from png_hash import decode

TMP = sys.argv[2]


def frames(folder):
    d = TMP + "/" + folder
    return [d + "/" + f for f in sorted(os.listdir(d))]


def rows(path):
    w, h, n, px = decode(path)
    flat = list(zip(px[0::n], px[1::n], px[2::n]))
    return [flat[y * w:(y + 1) * w] for y in range(h)]


pages = ("open", "back", "first", "on")
for a, b in [("slate-640x480-%d/" + p, p) for p in pages] + [("credits-640x480-%d/frames", "the credits")]:
    on, off = frames(a % 1), frames(a % 0)
    assert len(on) == len(off) > 10, "640x480, %s: %d frames scaled and %d not" % (b, len(on), len(off))
    for x, y in zip(on, off):
        assert open(x, "rb").read() == open(y, "rb").read(), "640x480, %s: scaled and unscaled differ" % b

seen = []
for page in pages:
    small, big = rows(frames("slate-640x480-1/" + page)[-1]), rows(frames("slate-1280x960-1/" + page)[-1])
    assert small == seen[1] if page == "on" else small not in seen, "%s: the page did not turn" % page
    seen.append(small)
    want = [[c for c in row for _ in (0, 1)] for row in small]
    for y in range(960):
        assert big[y] == want[y // 2], "1280x960, %s: row %d is not the slate's, twice as large" % (page, y)

gpu = "slate-1280x720-1-gpu/"
if os.path.isdir(TMP + "/" + gpu):
    for page in pages:
        for y, row in enumerate(rows(frames(gpu + page)[-1])):
            assert not any(max(c) > 8 for c in row[:150] + row[-150:]), \
                "OpenGL, %s: the scene shows beside the slate at row %d" % (page, y)


def white(run):
    """The credits' letters, a pixel they cover in part (1280x720) counted in part."""
    return sum(max(c) for row in rows(frames("credits-%s/frames" % run)[320]) for c in row
               if min(c) > 40 and max(c) - min(c) < 12) / 255.0


for size, times in (("1280x720", 16 / 9.0), ("1280x960", 4.0)):
    plain, more = white(size + "-0"), white(size + "-1")
    assert plain > 500, "%s: no text in the credits" % size
    assert abs(more - times * plain) < 0.15 * times * plain, \
        "%s: %d pixels of letters, unscaled %d, want %.2f times" % (size, more, plain, times)
EOF2
pass "the slate and its pages are the original's at 640x480 and twice as large at 1280x960, and the credits' text grows with the screen"
