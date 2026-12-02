#!/usr/bin/env bash
# More options, the new menu's first page (SOURCES/OPTIONS/, docs/plan/MENU_PLAN.md M1), walked
# by its keys from play. `menu_system 1` makes Options open it, so F4 reaches it in one press.
#
#   1. Down held walks every row once and wraps to the first: each listed setting is a row,
#      none twice, the switches today's pages hold are not listed, and Fix retail bugs leads
#      its fixes.
#   2. Right twice and Left once on the first row step it 60, 65, 70, 65, and lba2.cfg holds
#      the 65 written through Settings_Apply.
#   3. Up wraps to the last row, a retail fix; Right turns it off, and the master moves to
#      Custom (RetailFix_FixChanged), as the console does.
#   4. The page opens and is captured whole in the six Text languages at 1920x1080, and in
#      English at 640x480.
#   5. With today's menu (menu_system 0, the default), Options > Advanced options > More
#      options opens the page; Esc goes back to Advanced options, and Enter opens it again.
#   6. The game's Menus input (F10 on the keyboard, Start on a pad) leaves the page, as it
#      leaves today's menu.
#
# No run may trace a "problem" line: a console name in More options' own lists that names no
# setting, or a row left out because the page is full.
#
# The menu writes "menu: ..." trace lines to adeline.log; the checks read those.
# Tier: medium
TESTNAME=menu_more_options
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
LOG="$(user_dir)/adeline.log"
CFG="$(user_dir)/lba2.cfg"
cfg_has() { tr -d '\r' <"$CFG" | grep -qx "$1"; } # lba2.cfg is written with CRLF line ends
OUT="$(mktemp_ext .txt)"
trap 'rm -f "$OUT"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# play <resolution> <language> <console commands>: the commands run once the save has settled.
play() {
    rm -f "$LOG" "$CFG"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless --no-autosave --language "$2" \
        --resolution "$1" --vsync on ${NO_PACE[@]+"${NO_PACE[@]}"} --load "$(engine_path "$SAVE")" \
        --exec-at 60 "${MENU_SYSTEM-menu_system 1; }$3" --fixed-dt 16 --tick "${TICKS:-300}" --exit >"$OUT" 2>&1 \
        || fail "run '$3' at $1 in $2 returned non-zero"
    ! grep -q -- '--language: invalid' "$OUT" || fail "--language $2 was refused, so the run was in English"
    ! grep '^menu: problem' "$LOG" || fail "More options traced a problem"
}
# run <resolution> <language> <keys>: F4 opens the page from play, the keys walk it, and it closes.
run() {
    play "$1" "$2" "key 61 3; $3"
    grep -q 'menu: close menu' "$LOG" || fail "the menu did not close after '$3'"
}
cursor_rows() { sed -n 's/^menu: cursor \([a-z_0-9]*\).*/\1/p' "$LOG"; }

# 1. The walk. The cursor starts on the first row, so the trace names it when Down wraps to it,
# and the walk is every row up to the first one named a second time.
run 640x480 English "key down 400 30; key esc 2 460"
rows=$(cursor_rows)
walk=$(printf '%s\n' "$rows" | awk 'seen[$0]++ {exit} {print}')
n=$(printf '%s\n' "$walk" | wc -l | tr -d ' ')
[ "$n" -lt "$(printf '%s\n' "$rows" | wc -l | tr -d ' ')" ] || fail "Down never came round to a row again"
first=$(printf '%s\n' "$walk" | tail -n 1)
[ "$n" -ge 40 ] || fail "only $n rows: a settings table's rows are missing"
for s in menu_system cam_follow cam_interior snd_master gfx_texfilter; do
    printf '%s\n' "$walk" | grep -qx "$s" && fail "$s is listed, but today's pages hold it"
done
after=$(printf '%s\n' "$walk" | grep -A1 -x fix_retail | tail -n 1)
case "$after" in fix_*) ;; *) fail "Fix retail bugs is not followed by its fixes (next: '$after')" ;; esac

# 2. Left and Right step the first row and write lba2.cfg.
run 640x480 English "key right 2 30; key right 2 60; key left 2 90; key esc 2 130"
sets=$(sed -n "s/^menu: set $first=//p" "$LOG" | tr '\n' ' ')
[ "$sets" = "65 70 65 " ] || fail "$first stepped '$sets', want '65 70 65'"
cfg_has 'FollowCamReengageFrames: 65' || fail "lba2.cfg does not hold the 65 set"

# 3. A fix changed from the page moves the master to Custom.
run 640x480 English "key up 2 30; key right 2 60; key esc 2 100"
last=$(cursor_rows | tail -n 1)
case "$last" in fix_*) ;; *) fail "the last row is '$last', not a retail fix" ;; esac
grep -q "^menu: set $last=Off" "$LOG" || fail "Right did not turn $last off"
cfg_has 'RetailFixes: 2' || fail "the master is not Custom after a fix changed"

# 4. Every Text language at the top of the resolution list, English at its foot, captured as
# presented.
# The short codes: --language takes "Français" with its cedilla, not "Francais".
for spot in 640x480:EN 1920x1080:EN 1920x1080:FR 1920x1080:DE 1920x1080:SP 1920x1080:IT 1920x1080:PO; do
    res=${spot%%:*} lang=${spot#*:}
    out="$(mktemp_ext .png)"
    play "$res" "$lang" "ui menu-options $(engine_path "$out")"
    grep -q 'menu: open page=More options' "$LOG" || fail "More options did not open at $res in $lang"
    grep -q 'presented_matches_rendered=1' "$OUT" \
        || { rm -f "$out"; fail "More options at $res in $lang: the frame shown is not the frame drawn"; }
    [ -s "$out" ] || fail "no capture at $res in $lang"
    rm -f "$out"
done

# 5. Today's menu: Options' Advanced options is two rows up from its first, More options one
# row up from Advanced options' first. Each opening is a menu loop of its own (init), closed
# by Esc back to Advanced options; then Esc twice leaves Advanced options and Options.
MENU_SYSTEM='' TICKS=600 play 640x480 English "key 61 3; key up 2 40; key up 2 70; key enter 2 100; \
key up 2 140; key enter 2 170; key esc 2 230; key enter 2 280; key esc 2 340; key esc 2 400; key esc 2 460"
opens=$(grep -c '^menu: open page=More options' "$LOG")
closes=$(grep -c '^menu: close menu' "$LOG")
[ "$opens" = 2 ] && [ "$closes" = 2 ] || fail "today's menu opened More options $opens times and closed it $closes times, want 2 and 2"

# 6. F10 is scancode 67 (F4 is 61).
run 640x480 English "key 67 2 60"

# 7. Up held from play through F4 neither presses nor repeats; once let go, a press moves one row.
play 640x480 English "key up 150; key 61 3 20; key up 2 180; key esc 2 220"
moves=$(cursor_rows | wc -l | tr -d ' ')
[ "$moves" = 1 ] || fail "Up held through the opening moved the cursor $moves times, want 1 (the press after it)"

pass "$n rows walked, steps written, a fix moves the master to Custom, 7 captures, opened twice from today's menu, F10 leaves, a held key waits"
