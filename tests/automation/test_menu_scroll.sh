#!/usr/bin/env bash
# The new menu's window over a list longer than the screen (SOURCES/OPTIONS/, docs/plan/MENU_PLAN.md
# M2, #738), walked by its keys and the mouse wheel from play. `menu_system 1` makes Options open
# the hub; Display and graphics, the row below Language and interface, is longer than 640x480 holds.
#
#   1. Down through Display and graphics at 640x480: the window shows the first rows with a scroll
#      bar ("menu: view"), stays put while the cursor is inside it, moves a row at a time once the
#      cursor passes its last row, and goes back to the top when Down wraps to the first row.
#   2. The wheel moves the window without a key (`wheel`, a device's turn): two notches down from
#      the top move it two rows and take the cursor along to the first row shown; up past the top
#      stops at the top and leaves the cursor where it is. From the last row, one notch up takes
#      the cursor to the window's new last row.
#   3. A list that fits says nothing: Language and interface at 640x480 has no scroll bar, and the
#      wheel moves neither a window nor the cursor there.
#   4. With `menu_mouse 0` the wheel moves nothing, and what it turned meanwhile does not land once
#      the mouse is on again; the next notch does.
#
# The row counts are read from the trace, not assumed: Renderer and Fullscreen come and go by build.
# No run may trace a "problem" line.
# Tier: medium
TESTNAME=menu_scroll
. "$(dirname "$0")/lib.sh"
precheck
export LC_ALL=C # the log holds the game font's CP850 too; every match here is by bytes

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
LOG="$(user_dir)/adeline.log"
CFG="$(user_dir)/lba2.cfg"
OUT="$(mktemp_ext .txt)"
trap 'rm -f "$OUT"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# play <page> <console commands>: Options, then the page, then the commands, at 640x480.
play() {
    rm -f "$LOG" "$CFG"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless --no-autosave --language English \
        --resolution 640x480 --vsync on ${NO_PACE[@]+"${NO_PACE[@]}"} --load "$(engine_path "$SAVE")" \
        --exec-at 60 "menutrace 1; menu_system 1; $2" --fixed-dt 16 --tick 400 --exit >"$OUT" 2>&1 \
        || fail "run '$2' returned non-zero"
    ! grep -q 'Unknown command: wheel' "$OUT" || fail "the console has no wheel command"
    ! grep '^\[INFO\] menu: problem' "$LOG" || fail "the menu traced a problem"
    grep -q "\[INFO\] menu: open page=$1\$" "$LOG" || fail "the hub did not open $1"
    PAGE=$1
}
# The page's own lines, from its opening to its closing.
on_page() {
    awk -v page="$PAGE" '$0 == "[INFO] menu: open page=" page { open = 1; next }
        $0 == "[INFO] menu: close page=" page { exit }
        open && sub(/^\[INFO\] menu: /, "") { print }' "$LOG"
}
views() { on_page | sed -n 's/^view first=\([0-9]*\) .*/\1/p' | paste -sd, -; }
rows() { on_page | sed -n 's/^cursor \(.*\)/\1/p'; }
DISPLAY="Display and graphics"
# Each key waits for the menu to get where it leads; a wheel turn, which is no key, waits 20 polls.
TO_DISPLAY="key 61 3; waitfor menu Options; key down 2; waitfor cursor $DISPLAY; key enter 2; waitfor menu $DISPLAY"
TO_LANG="key 61 3; waitfor menu Options; key enter 2; waitfor menu Language and interface"
step() { printf 'key %s 2; waitfor menu %s; ' "$1" "$2"; } # step <key> <page>
turn() { printf 'wheel %s; wait 20 polls; ' "$1"; }
BACK="key esc 2; waitfor menu Options; key esc 2; waitfor play" # out to the hub, then play

# 1. Down until it wraps: the page's rows and the window over them.
downs="" # more Downs than any build has rows
for _ in 1 2 3 4 5 6 7 8 9 10; do downs="$downs$(step down "$DISPLAY")"; done
play "$DISPLAY" "$TO_DISPLAY; $downs$BACK"
first=$(on_page | sed -n 's/^view first=0 visible=\([0-9]*\) total=\([0-9]*\)$/\1 \2/p' | head -1)
[ -n "$first" ] || fail "$DISPLAY at 640x480 drew no scroll bar: $(on_page | grep '^view' | paste -sd, -)"
read -r V T <<<"$first"
[ "$V" -lt "$T" ] || fail "the window shows $V of $T rows"
# The rows the cursor came to, in order: Resolution, where the page opens, comes last, at the wrap.
order=$(rows | awk '!seen[$0]++' | paste -sd, -)
n=$(rows | awk '!seen[$0]++' | wc -l | tr -d ' ')
[ "$n" -eq "$T" ] || fail "Down came to $n rows ('$order'), the bar counts $T"
want=0
for ((i = 1; i <= T - V; i++)); do want="$want,$i"; done
want="$want,0"
# Up to the wrap: Downs past it walk on into the window at the top.
got=$(views | cut -d, -f"1-$((T - V + 2))")
[ "$got" = "$want" ] || fail "Down moved the window '$(views)', want '$want' first ($V of $T rows)"
[ "$(rows | sed -n "${T}p")" = Resolution ] || fail "Down $T times did not wrap to Resolution: '$order'"

# The rows as the page lists them, Resolution first, for the wheel's checks.
ROW=(Resolution)
while IFS= read -r r; do ROW+=("$r"); done < <(rows | awk '!seen[$0]++' | grep -vx Resolution)

# 2. The wheel from the top: two notches down, then five up.
play "$DISPLAY" "$TO_DISPLAY; $(turn -2)$(turn 5)$BACK"
down=$((T - V < 2 ? T - V : 2))
want="scroll $down (wheel),cursor ${ROW[$down]} (pointer),view first=$down visible=$V total=$T,scroll 0 (wheel)"
want="$want,view first=0 visible=$V total=$T"
got=$(on_page | grep '^\(scroll\|cursor\|view\)' | sed 1d | paste -sd, -) # less the opening view
[ "$got" = "$want" ] || fail "the wheel from the top gave '$got', want '$want'"

# From the last row (Up wraps to it), one notch up.
play "$DISPLAY" "$TO_DISPLAY; $(step up "$DISPLAY")$(turn 1)$BACK"
last=$((T - 1))
want="cursor ${ROW[$last]},view first=$((T - V)) visible=$V total=$T,scroll $((T - V - 1)) (wheel)"
want="$want,cursor ${ROW[$((last - 1))]} (pointer),view first=$((T - V - 1)) visible=$V total=$T"
got=$(on_page | grep '^\(scroll\|cursor\|view\)' | sed 1d | paste -sd, -)
[ "$got" = "$want" ] || fail "one notch up from the last row gave '$got', want '$want'"

# 3. A page that fits: no bar, and the wheel moves nothing.
play "Language and interface" "$TO_LANG; $(turn -2)$(turn 2)$BACK"
! on_page | grep '^\(view\|scroll\)' || fail "Language and interface at 640x480 traced a window"
! on_page | grep '^cursor' || fail "the wheel moved the cursor on Language and interface, which has no window"

# 4. The menu mouse off, on, and a notch after it.
play "$DISPLAY" "$TO_DISPLAY; menu_mouse 0; $(turn -2)menu_mouse 1; wait 20 polls; $(turn -1)$BACK"
want="scroll 1 (wheel),cursor ${ROW[1]} (pointer),view first=1 visible=$V total=$T"
got=$(on_page | grep '^\(scroll\|cursor\|view\)' | sed 1d | paste -sd, -)
[ "$got" = "$want" ] || fail "the wheel with the menu mouse off, then on, gave '$got', want '$want'"

pass "Down moves the window over $DISPLAY's $T rows ($V shown at 640x480) and wraps it to the top, the wheel moves it and takes the cursor along, and a page that fits has none"
