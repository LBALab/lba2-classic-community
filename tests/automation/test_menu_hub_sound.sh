#!/usr/bin/env bash
# The new menu's hub and its Sound page (SOURCES/OPTIONS/, docs/plan/MENU_PLAN.md M2), walked by
# their keys from play. `menu_system 1` makes Options open the hub, so F4 reaches it in one press.
#
#   1. The hub opens on Language and interface, lists it, Display and graphics, Sound, Controls
#      and camera and Advanced and reset, and Down comes round; on each row the voice says its
#      help (MENU_HELP.TSV).
#   2. Sound lists its rows once each and comes round. A headless run has no audio, so no speech:
#      the Voices row is not there, as today's Sound page has none without speech.
#   3. Left on General volume steps it 127, 119, 111; Right on Reverse stereo turns it on, and
#      Enter off and on again. lba2.cfg holds what was set, under today's keys (MasterVolume,
#      ReverseStereo), written through Settings_Apply when the game leaves.
#   4. The hub and the Sound page are captured whole in the six Text languages at 1920x1080 and in
#      English at 640x480, the frame shown the frame drawn.
#
# No run may trace a "problem" line: a console name in the menu's own lists that names no
# setting.
#
# Console `menutrace 1` has the menu write "[INFO] menu: ..." trace lines to adeline.log; the
# checks read those.
# Tier: medium
TESTNAME=menu_hub_sound
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
LOG="$(user_dir)/adeline.log"
CFG="$(user_dir)/lba2.cfg"
cfg_has() { tr -d '\r' <"$CFG" | grep -qx "$1"; } # lba2.cfg is written with CRLF line ends
OUT="$(mktemp_ext .txt)"
trap 'rm -f "$OUT"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# play <resolution> <language> <console commands> [walk]: the commands run once the save has
# settled. A walk is a script of its own, for a menu one of the commands opens (`ui`): that
# command holds the commands' script until the menu closes, and the walk steps through it.
play() {
    local walkargs=()
    [ -n "${4:-}" ] && walkargs=(--exec "$4")
    rm -f "$LOG" "$CFG"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless --no-autosave --language "$2" \
        --resolution "$1" --vsync on ${NO_PACE[@]+"${NO_PACE[@]}"} --load "$(engine_path "$SAVE")" \
        --exec-at 60 "menutrace 1; menu_system 1; $3" ${walkargs[@]+"${walkargs[@]}"} --fixed-dt 16 --tick 300 --exit >"$OUT" 2>&1 \
        || fail "run '$3' at $1 in $2 returned non-zero"
    ! grep -q -- '--language: invalid' "$OUT" || fail "--language $2 was refused, so the run was in English"
    ! grep '^\[INFO\] menu: problem' "$LOG" || fail "the menu traced a problem"
    grep -q '\[INFO\] menu: open page=Options' "$LOG" || fail "F4 did not open the hub at $1 in $2"
}
# Each key waits for the menu to get where it leads: to <key> <row>; into <page>; step <key> <page>,
# on the row.
to() { printf 'key %s 2; waitfor cursor %s; ' "$1" "$2"; }
into() { printf 'key enter 2; waitfor menu %s' "$1"; }
step() { printf 'key %s 2; waitfor menu %s; ' "$1" "$2"; }
HUB="waitfor menu Options; $(to down "Display and graphics")$(to down Sound)$(into Sound)" # its third row
BACK="key esc 2; waitfor menu Options; key esc 2; waitfor play" # out to the hub, then play
# The rows the cursor came to, in order, up to the first one named a second time; with a page,
# from when that page opened.
walk() {
    awk -v page="${1:-}" 'page != "" && !open { if ($0 == "[INFO] menu: open page=" page) open = 1; next }
        sub(/^\[INFO\] menu: cursor /, "") { if (seen[$0]++) exit; print }' "$LOG"
}
# What the voice said on each row the cursor came to: "row<TAB>text".
said() {
    awk '/^\[INFO\] menu: cursor /{row = substr($0, 21); next}
        /^\[INFO\] menu: say / && row != "" {print row "\t" substr($0, 18); row = ""}' "$LOG"
}
help_en() { awk -F'\t' -v id="$1" '$1 == id {print $2}' "$REPO/SOURCES/MENU_HELP.TSV"; }
# The short line, as the voice says it before long help's "@P" turn.
says() { # says <row> <MENU_HELP id>
    local got want
    got=$(said | awk -F'\t' -v r="$1" '$1 == r {print $2; exit}')
    want=$(help_en "$2")
    [ -n "$want" ] || fail "MENU_HELP.TSV has no $2"
    case "$got" in "$want" | "$want @P"*) ;; *) fail "on $1 the voice says '$got', not $2 ('$want')" ;; esac
}

# 1. The hub. It opens on Language and interface and says so; Down five times comes round.
down=$(step down Options)
play 640x480 English "key 61 3; waitfor menu Options; $down$down$down$down${down}key esc 2; waitfor play"
hub=$(walk | paste -sd, -)
want="Display and graphics,Sound,Controls and camera,Advanced and reset,Language and interface"
[ "$hub" = "$want" ] || fail "Down on the hub came to '$hub', want '$want'"
grep -q "^\[INFO\] menu: say $(help_en MENU_HELP_LANGUAGE_INTERFACE)\$" "$LOG" \
    || fail "the hub did not open saying Language and interface's help"
says "Display and graphics" MENU_HELP_DISPLAY_GRAPHICS
says "Sound" MENU_HELP_SOUND
says "Controls and camera" MENU_HELP_CONTROLS_CAMERA
says "Advanced and reset" MENU_HELP_ADVANCED_RESET
grep -q '\[INFO\] menu: close options' "$LOG" || fail "Esc on the hub did not close the menu"

# 2. Sound's rows, Down held until it comes round.
play 640x480 English "key 61 3; $HUB; key down 60; waitfor menu Sound; $BACK"
grep -q '\[INFO\] menu: open page=Sound' "$LOG" || fail "Enter on the hub's third row did not open Sound"
rows=$(walk Sound | paste -sd, -)
want="Sound effects volume,Music volume,Reverse stereo,General volume"
[ "$rows" = "$want" ] || fail "Sound's rows came '$rows', want '$want' (no Voices row without speech)"
says "Sound effects volume" MENU_HELP_SFX
says "Music volume" MENU_HELP_MUSIC
says "Reverse stereo" MENU_HELP_REVERSE_STEREO
says "General volume" MENU_HELP_MASTER

# 3. Steps, and what lba2.cfg keeps of them.
play 640x480 English "key 61 3; $HUB; $(step left Sound)$(step left Sound)$(to up "Reverse stereo")\
$(step right Sound)$(step enter Sound)$(step enter Sound)$BACK"
sets=$(sed -n 's/^\[INFO\] menu: set //p' "$LOG" | paste -sd, -)
want="master=119,master=111,reverse_stereo=On,reverse_stereo=Off,reverse_stereo=On"
[ "$sets" = "$want" ] || fail "the steps set '$sets', want '$want'"
cfg_has 'MasterVolume: 111' || fail "lba2.cfg does not hold the General volume set (111)"
cfg_has 'ReverseStereo: 1' || fail "lba2.cfg does not hold Reverse stereo on"

# 4. The hub, and Sound reached from it before the capture is taken, in every Text language.
# The short codes: --language takes "Français" with its cedilla, not "Francais".
captures=0
for spot in 640x480:EN 1920x1080:EN 1920x1080:FR 1920x1080:DE 1920x1080:SP 1920x1080:IT 1920x1080:PO; do
    res=${spot%%:*} lang=${spot#*:}
    for page in Options Sound; do
        out="$(mktemp_ext .png)"
        walk=""
        [ "$page" = Sound ] && walk=$HUB
        play "$res" "$lang" "ui menu-options $(engine_path "$out")" "$walk"
        grep -q "\[INFO\] menu: open page=$page" "$LOG" || { rm -f "$out"; fail "$page did not open at $res in $lang"; }
        grep -q 'presented_matches_rendered=1' "$OUT" \
            || { rm -f "$out"; fail "$page at $res in $lang: the frame shown is not the frame drawn"; }
        [ -s "$out" ] || fail "no capture of $page at $res in $lang"
        rm -f "$out"
        captures=$((captures + 1))
    done
done

pass "the hub opens on Language and interface and comes round, Sound's four rows say their help, steps written to lba2.cfg, $captures captures"
