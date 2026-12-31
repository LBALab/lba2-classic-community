#!/usr/bin/env bash
# The new menu's Font row (MenuFont, SOURCES/OPTIONS/OPTIONS_FONT.CPP): its text in Zilla Slab Bold,
# drawn over the frame at the screen's resolution.
#
#   1. The row turns it on at once and back, and lba2.cfg keeps it. The page's letters change, and
#      come back as they were.
#   2. A name typed on Save game stays up whole while the caret blinks by its last letter, an f,
#      which leans towards it.
#   3. A name may be as long as with the game's font: the 1997 menu's field has to hold it.
#   4. After the menu the game's frame is the one it is with the game's font: no letter is left on it.
# Tier: medium
TESTNAME=menu_font
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "python3 needed to read the frames"
software_renderer
export LC_ALL=C
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

dump() { # dump <run> <folder> <polls>
    mkdir -p "$tmp/$1/$2"
    printf 'framedump %s\nwait %d polls\nframedump off\n' "$(engine_path "$tmp/$1/$2")" "$3"
}
run() { # run <name> <commands> <args...>
    local n=$1
    printf 'menutrace 1\nmenu_system 1\nmenu_font 0\n%s\n' "$2" >"$tmp/$n.cfg"
    shift 2
    ctl --user-dir "$(engine_path "$tmp/$n")" --language English --vsync on --fixed-dt 16 --no-autosave \
        --exec-file "$(engine_path "$tmp/$n.cfg")" "$@" --tick 600 --exit >"$tmp/$n.out" 2>"$tmp/$n.err" </dev/null
    echo $? >"$tmp/$n.rc"
}
ROW='menu_background 3
waitfor title
key down 2
waitfor cursor Options Menu
key enter 2
waitfor menu Options
key enter 2
waitfor menu Language and interface
key up 2
wait 5 polls
key up 2
wait 5 polls
key up 2
waitfor cursor Font'
row() {
    printf '%s\nwait 100 polls\n' "$ROW"
    dump row game 3
    printf 'key right 2\nwait 100 polls\n'
    dump row zilla 3
    printf 'key right 2\nwait 100 polls\n'
    dump row back 3
    printf 'key right 2\nwait 10 polls\nkey esc 2\nwaitfor menu Options\nexit\n'
}
# The name is typed a key at a time: l e a f, then x until there is no more room.
save_name() { # save_name <run> <font>
    printf 'menu_font %s\ninput_keyboard 1\nwaitfor play\nwait 20\nkey 59 2\nwaitfor menu Save game\n' "$2"
    printf 'waitfor cursor New save\nkey enter 2\nwait 6 polls\n'
    for k in 15 8 4 9; do printf 'key %d 2\nwait 5 polls\n' $k; done
    dump "$1" name 60
    printf 'key esc 2\nwait 6 polls\nkey esc 2\nwaitfor play\nwait 20\n'
    dump "$1" play 2
    printf 'key 59 2\nwaitfor menu Save game\nwaitfor cursor New save\nkey enter 2\nwait 6 polls\n'
    for _ in {1..45}; do printf 'key 26 2\nwait 4 polls\n'; done
    printf 'key enter 2\nwaitfor play\nexit\n'
}
run row "$(row)" --resolution 1280x720 --boot title &
run name1 "$(save_name name1 1)" --resolution 640x480 --load "$(engine_path "$SAVE")" &
run name0 "$(save_name name0 0)" --resolution 640x480 --load "$(engine_path "$SAVE")" &
wait
for n in row name1 name0; do
    [ "$(cat "$tmp/$n.rc" 2>/dev/null)" = 0 ] || fail "$n: the run failed: $(tail -2 "$tmp/$n.err")"
    ! grep '^\[INFO\] menu: problem' "$tmp/$n/adeline.log" || fail "$n: the menu traced a problem"
done
sets=$(sed -n 's/^\[INFO\] menu: set //p' "$tmp/row/adeline.log" | paste -sd, -)
[ "$sets" = "font=Zilla Slab Bold,font=Game default,font=Zilla Slab Bold" ] || fail "Right on Font set '$sets'"
tr -d '\r' <"$tmp/row/lba2.cfg" | grep -qx 'MenuFont: 1' || fail "lba2.cfg does not hold MenuFont: 1"

named() { (cd "$tmp/$1/save" && for f in [wW]*.[lL][bB][aA]; do printf '%s\n' "$f"; done); }
[ "$(named name0)" = "$(named name1)" ] || fail "the longest name is '$(named name1)', with the game's font '$(named name0)'"
case "$(named name0)" in *'*'*) fail "no save was written under the long name" ;; esac

python3 - "$REPO/scripts/dev" "$tmp" >"$tmp/said" 2>&1 <<'EOF2' || fail "$(cat "$tmp/said")"
import glob, sys
sys.path.insert(0, sys.argv[1])
from png_hash import decode

def frames(name):
    out = [decode(f) for f in sorted(glob.glob("%s/%s/*.png" % (sys.argv[2], name)))]
    assert out, "no frame of %s" % name
    return out

def white(img, x0, y0, x1, y1):
    w, h, n, px = img
    return [(x, y) for y in range(y0, y1) for x in range(x0, x1)
            if min(px[(y * w + x) * n:(y * w + x) * n + 3]) > 200]

# The title, still and over black: from the game's letters to Zilla's and back.
title = (300, 0, 980, 100)
game, zilla, back = (white(frames("row/" + f)[-1], *title) for f in ("game", "zilla", "back"))
assert len(game) > 1000 and len(zilla) > 1000, "the title holds %d and %d white pixels" % (len(game), len(zilla))
assert game == back, "the title did not come back as it was"
common = len(set(game) & set(zilla))
assert common < 0.8 * len(game), "the letters did not change"

# "leaf" in the middle of its row, New save's, with the caret and without.
shown = [len(white(f, 200, 200, 440, 420)) for f in frames("name1/name")]
assert min(shown) > 200, "the typed name was gone in a frame: %s white pixels" % sorted(set(shown))
assert max(shown) - min(shown) > 40, "the caret never blinked: %s" % sorted(set(shown))

a, b = frames("name0/play")[-1], frames("name1/play")[-1]
assert a == b, "after the menu the game's frame is not the one it is with the game's font"
EOF2
pass "the Font row turns Zilla Slab on and off, a typed name stays whole, and nothing is left on the game"
