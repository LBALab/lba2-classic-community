#!/usr/bin/env bash
# The new menu's Advanced and reset page (SOURCES/OPTIONS/, docs/plan/MENU_PLAN.md M2), walked by
# its keys from play. `menu_system 1` makes Options open the hub; Advanced and reset is its last
# row, so Up comes round to it.
#
#   1. Enter opens the page on Fix retail bugs; Down comes round through Ask before overwriting,
#      More options and Console, each row saying its help (MENU_HELP.TSV). What Console opens: test_menu_console.sh.
#   2. Fix retail bugs steps as today's row did (RetailFix_MenuNext): from Yes, Right goes No,
#      Yes, No and Left Yes, No, Yes while every fix is at its default. With a fix off, Custom comes
#      in: Right from it goes Yes, No, Custom. lba2.cfg keeps the master under RetailFixes and
#      the fix as the console left it.
#   3. The row reads the setting live: set to No from the console first, Right goes to Yes.
#   4. The page is captured whole in the six Text languages at 1920x1080 and in English at
#      640x480, the frame shown the frame drawn.
#
# No run may trace a "problem" line.
# Tier: medium
TESTNAME=menu_advanced
. "$(dirname "$0")/lib.sh"
precheck
export LC_ALL=C # the log holds the game font's CP850 too; every match here is by bytes

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
LOG="$(user_dir)/adeline.log"
CFG="$(user_dir)/lba2.cfg"
cfg_has() { tr -d '\r' <"$CFG" | grep -qx "$1"; } # lba2.cfg is written with CRLF line ends
OUT="$(mktemp_ext .txt)"
trap 'rm -f "$OUT" "${out:-}"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# play <resolution> <language> <console commands> [walk]: the commands run once the save has
# settled. A walk is a script of its own, for a menu one of the commands opens (`ui`): that
# command holds the commands' script until the menu closes, and the walk steps through it.
play() {
    local walkargs=()
    [ -n "${4:-}" ] && walkargs=(--exec "$4")
    rm -f "$LOG" "$CFG"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless --no-autosave --language "$2" \
        --resolution "$1" --vsync on ${NO_PACE[@]+"${NO_PACE[@]}"} --load "$(engine_path "$SAVE")" \
        --exec-at 60 "menutrace 1; menu_system 1; $3" ${walkargs[@]+"${walkargs[@]}"} --fixed-dt 16 --tick 400 --exit >"$OUT" 2>&1 \
        || fail "run '$3' at $1 in $2 returned non-zero"
    ! grep -q -- '--language: invalid' "$OUT" || fail "--language $2 was refused"
    ! grep '^\[INFO\] menu: problem' "$LOG" || fail "the menu traced a problem"
    grep -q '\[INFO\] menu: open page=Advanced and reset' "$LOG" \
        || fail "Up and Enter on the hub did not open Advanced and reset at $1"
}
PAGE="Advanced and reset"
# Each key waits for the menu to get where it leads: to <key> <row>; into <page>; step <key>, on
# the row.
to() { printf 'key %s 2; waitfor cursor %s; ' "$1" "$2"; }
into() { printf 'key enter 2; waitfor menu %s' "$1"; }
step() { printf 'key %s 2; waitfor menu %s; ' "$1" "$PAGE"; }
HUB="waitfor menu Options; $(to up "$PAGE")$(into "$PAGE")" # Up comes round to the hub's last row
OPEN="key 61 3; $HUB"                                       # from play
BACK="key esc 2; waitfor menu Options; key esc 2; waitfor play" # out to the hub, then play
# The rows the cursor came to on the page, in order, up to the first one named a second time.
walk() {
    awk -v page="$PAGE" '!open { if ($0 == "[INFO] menu: open page=" page) open = 1; next }
        sub(/^\[INFO\] menu: cursor /, "") { if (seen[$0]++) exit; print }' "$LOG"
}
said() {
    awk '/^\[INFO\] menu: cursor /{row = substr($0, 21); next}
        /^\[INFO\] menu: say / && row != "" {print row "\t" substr($0, 18); row = ""}' "$LOG"
}
help_en() { awk -F'\t' -v id="$1" '$1 == id {print $2}' "$REPO/SOURCES/MENU_HELP.TSV"; }
says() { # says <row> <MENU_HELP id>
    local got want
    got=$(said | awk -F'\t' -v r="$1" '$1 == r {print $2; exit}')
    want=$(help_en "$2")
    [ -n "$want" ] || fail "MENU_HELP.TSV has no $2"
    case "$got" in "$want" | "$want @P"*) ;; *) fail "on $1 the voice says '$got', not $2 ('$want')" ;; esac
}
sets() { sed -n 's/^\[INFO\] menu: set //p' "$LOG" | paste -sd, -; }

# 1. The page's rows, Down held until it comes round.
play 640x480 English "$OPEN; key down 60; waitfor menu $PAGE; $BACK"
rows=$(walk | paste -sd, -)
want="Ask before overwriting,More options,Console,Fix retail bugs"
[ "$rows" = "$want" ] || fail "the page's rows came '$rows', want '$want'"
says "Fix retail bugs" MENU_HELP_FIX_BUGS
says "Ask before overwriting" MENU_HELP_ASK_OVERWRITE
says "More options" MENU_HELP_MORE_OPTIONS
says "Console" MENU_HELP_CONSOLE

# 2. Right three times, then Left three times, with every fix at its default.
play 640x480 English "$OPEN; $(step right)$(step right)$(step right)$(step left)$(step left)$(step left)$BACK"
want="fix_bugs=No,fix_bugs=Yes,fix_bugs=No,fix_bugs=Yes,fix_bugs=No,fix_bugs=Yes"
[ "$(sets)" = "$want" ] || fail "with every fix on, the row set '$(sets)', want '$want'"
cfg_has "RetailFixes: 1" || fail "lba2.cfg does not hold RetailFixes: 1"
# A fix turned off from the console moves the master to Custom (RetailFix_FixChanged).
play 640x480 English "fix_jetpack_turn 0; $OPEN; $(step right)$(step right)$(step right)$BACK"
want="fix_bugs=Yes,fix_bugs=No,fix_bugs=Custom"
[ "$(sets)" = "$want" ] || fail "with a fix off, the row set '$(sets)', want '$want'"
for kv in "RetailFixes: 2" "RetailFixJetpackTurn: 0"; do
    cfg_has "$kv" || fail "lba2.cfg does not hold $kv"
done

# 3. Set to No before the menu opens.
play 640x480 English "fix_retail 0; $OPEN; $(step right)$BACK"
[ "$(sets)" = "fix_bugs=Yes" ] || fail "from No set on the console, Right set '$(sets)', want fix_bugs=Yes"

# 4. The page reached from the hub before the capture is taken, in every Text language.
captures=0
for spot in 640x480:EN 1920x1080:EN 1920x1080:FR 1920x1080:DE 1920x1080:SP 1920x1080:IT 1920x1080:PO; do
    res=${spot%%:*} lang=${spot#*:}
    out="$(mktemp_ext .png)"
    play "$res" "$lang" "ui menu-options $(engine_path "$out")" "$HUB"
    grep -q 'presented_matches_rendered=1' "$OUT" \
        || { rm -f "$out"; fail "the page at $res in $lang: the frame shown is not the frame drawn"; }
    [ -s "$out" ] || fail "no capture of the page at $res in $lang"
    rm -f "$out"
    captures=$((captures + 1))
done

pass "the page's rows come round saying their help, Fix retail bugs steps as today's row did and lba2.cfg keeps it, it reads the live value, $captures captures"
