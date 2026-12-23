#!/usr/bin/env bash
# The new menu's game menu has the LBA 2 logo with the cc for its title (SOURCES/OPTIONS/
# OPTIONS_LOGO.CPP), painted over the frame as it is presented. Counted in the frames shown
# (`framedump`), as pixels of the logo's own colours where it goes; tests/menu_logo has the rules.
#
#   1. With no save the title opens on the menu, the logo builds in, and New Game fades it out
#      with the menu: nothing of it is left in the intro.
#   2. With a save the logo builds in on Resume Game and gives way to the save's picture; the
#      cursor on New Game brings the logo back.
#   3. Over a game it is there as the menu opens and gone as play goes on.
# Tier: small
TESTNAME=menu_logo
. "$(dirname "$0")/lib.sh"
precheck
python3 -c 'from PIL import Image' 2>/dev/null || skip "python3 with Pillow needed to read the frames"
software_renderer
export LC_ALL=C
LBA2_TEST_SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$LBA2_TEST_SAVE" ] || skip "fixture save missing: $LBA2_TEST_SAVE"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

walk() { # walk <name> <fresh|returning> <script>
    local d="$tmp/$1"
    mkdir -p "$d/user" "$d/frames"
    seed_menu_save_dir "$d/user" "$2"
    printf 'menu_system 1\nframedump %s\nwaitfor title\n%b' "$(engine_path "$d/frames")" "$3" >"$d/walk.cfg"
    ctl --user-dir "$(engine_path "$d/user")" --language English --resolution 640x480 --vsync on \
        --fixed-dt 40 --boot title --exec-file "$(engine_path "$d/walk.cfg")" --tick 60 --exit \
        >"$d/log" 2>&1 </dev/null
    echo $? >"$d/rc"
}
walk fresh fresh 'wait 90 polls\nkey enter 2\nwait 40 polls\nexit\n' &
walk save returning 'wait 150 polls\nkey down 2\nwaitfor cursor New Game\nwait 5 polls\nexit\n' &
walk play returning 'key enter 2\nwaitfor play\nwait 20\nkey esc 2\nwaitfor title\nwait 10 polls\nkey esc 2\nwaitfor play\nwait 5\nexit\n' &
wait
for w in fresh save play; do
    [ "$(cat "$tmp/$w/rc")" = 0 ] || fail "$w: the run failed: $(tail -2 "$tmp/$w/log")"
done

# seen <walk>: the walk as runs of frames, "-" without the logo's yellow and "L" with it, "b" before
# an L that began at under a third of what it came to: built in.
seen() {
    python3 - "$tmp/$1/frames" <<'PY'
import os, sys
from itertools import groupby
from PIL import Image
folder, counts = sys.argv[1], []
for name in sorted(os.listdir(folder)):
    top = Image.open(os.path.join(folder, name)).convert("RGB").crop((220, 0, 420, 130))
    counts.append(sum(n for n, (r, g, b) in top.getcolors(200 * 130) if r > 235 and g > 200 and 80 < b < 190))
out = ""
for there, run in groupby(counts, lambda n: n >= 100):
    run = list(run)
    out += ("b" if run[0] * 3 < max(run) else "") + "L" if there else "-"
print(out)
PY
}
fresh=$(seen fresh) save=$(seen save) play=$(seen play)
[ "$fresh" = "-bL-" ] || fail "with no save the logo went '$fresh', want '-bL-': built in, then gone with New Game"
[ "$save" = "-bL-L" ] || fail "with a save the logo went '$save', want '-bL-L': built in, gone for the picture, back off it"
[ "$play" = "-L-" ] || fail "over a game the logo went '$play', want '-L-'"

pass "the logo builds in, gives way to the picture, fades out with New Game, and is there only while the menu is over a game"
