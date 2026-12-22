#!/usr/bin/env bash
# The new menu's Display and graphics page (SOURCES/OPTIONS/, docs/plan/MENU_PLAN.md M2), walked
# by its keys from play. `menu_system 1` makes Options open the hub; Display and graphics is the
# row below Language and interface.
#
#   1. Enter opens the page; Resolution, Renderer, Fullscreen, Vsync, Frame rate, Texture filter,
#      Dithered shading and Scaling come round, each saying its help (MENU_HELP.TSV). Where no window is
#      possible there is no Fullscreen row, as on today's Display page. The three rendering rows
#      are the software renderer's, hidden while a GPU renderer draws; a headless run draws in
#      software.
#   2. Resolution steps in place: Right switches to the next size in the list with the page open,
#      Left back, each a real switch ("menu: screen"), and lba2.cfg keeps the size it ended on.
#      A size above 480 rows is marked unfinished. From a size off the list, below all of it,
#      Right goes to the smallest size larger and Left round to the largest.
#   3. Vsync, Texture filter, Dithered shading and Scaling step as today's rows do, Frame rate as
#      the console's `fps` does (the game's count in play, not kept in lba2.cfg), Texture filter
#      round its three values and back with Left, and lba2.cfg keeps each. Right on Renderer
#      tries the GPU renderers, which a headless run cannot start, and stays on Software, as
#      More options' Graphics row does.
#   4. The page is captured whole in the six Text languages at 1920x1080 and in English at
#      640x480, the frame shown the frame drawn.
#
# No run may trace a "problem" line.
# Tier: medium
TESTNAME=menu_display
. "$(dirname "$0")/lib.sh"
precheck
export LC_ALL=C # the log holds the game font's CP850 too; every match here is by bytes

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
    local walk=()
    [ -n "${4:-}" ] && walk=(--exec "$4")
    rm -f "$LOG" "$CFG"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless --no-autosave --language "$2" \
        --resolution "$1" --vsync on ${NO_PACE[@]+"${NO_PACE[@]}"} --load "$(engine_path "$SAVE")" \
        --exec-at 60 "menutrace 1; menu_system 1; $3" ${walk[@]+"${walk[@]}"} --fixed-dt 16 --tick 400 --exit \
        >"$OUT" 2>&1 || fail "run '$3' at $1 in $2 returned non-zero: $(grep -m1 'never finished\|stopped short' "$OUT")"
    ! grep -q -- '--language: invalid' "$OUT" || fail "--language $2 was refused"
    ! grep '^\[INFO\] menu: problem' "$LOG" || fail "the menu traced a problem"
    grep -q '\[INFO\] menu: open page=Display and graphics' "$LOG" \
        || fail "Down and Enter on the hub did not open Display and graphics at $1"
}
PAGE="Display and graphics"
# Each key waits for the menu to get where it leads: to <key> <row>; into <page>.
to() { printf 'key %s 2; waitfor cursor %s; ' "$1" "$2"; }
into() { printf 'key enter 2; waitfor menu %s' "$1"; }
HUB="waitfor menu Options; $(to down "$PAGE")$(into "$PAGE")" # the hub's row below Language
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

# 1. The page's rows, Down held until it comes round, and the hub's help for the page.
play 640x480 English "$OPEN; key down 80; wait 100 polls; $BACK"
rows=$(walk | paste -sd, -)
full="Renderer,Fullscreen,Vsync,Frame rate,Texture filter,Dithered shading,Scaling,Resolution"
case "$rows" in
"$full") window=yes ;;
"${full/Fullscreen,/}") window=no ;;
*) fail "the page's rows came '$rows', want '$full' (or without Fullscreen where no window is possible)" ;;
esac
grep -qF "menu: say $(help_en MENU_HELP_DISPLAY_GRAPHICS)" "$LOG" || fail "the hub's row did not say MENU_HELP_DISPLAY_GRAPHICS"
says Resolution MENU_HELP_RESOLUTION
[ "$window" = no ] || says Fullscreen MENU_HELP_FULLSCREEN
says Vsync MENU_HELP_VSYNC
says "Frame rate" MENU_HELP_FPS
says Renderer MENU_HELP_RENDERER
says "Texture filter" MENU_HELP_TEXTURE_FILTER
says "Dithered shading" MENU_HELP_DITHERING
says Scaling MENU_HELP_SCALING

# 2. Resolution: Right switches to the next size with the page open, Left comes back.
play 640x480 English "$OPEN; key right 2; wait 30 polls; key left 2; wait 30 polls; key right 2; wait 30 polls; $BACK"
switches=$(grep -c '^\[INFO\] menu: screen ' "$LOG")
[ "$switches" -eq 3 ] || fail "Right, Left, Right on Resolution switched the screen $switches times, want 3"
steps=$(sets)
first=${steps%%,*} # resolution=<the next size>
next=${first#resolution=}
[ "$steps" = "resolution=$next,resolution=640x480 (Original),resolution=$next" ] \
    || fail "Right, Left, Right on Resolution set '$steps'"
size=${next%% *}
case "$next" in
*" (unfinished)") [ "${size#*x}" -gt 480 ] || fail "$size is marked unfinished at 480 rows or fewer" ;;
*) [ "${size#*x}" -le 480 ] || fail "$size, above 480 rows, is not marked unfinished" ;;
esac
if ! cfg_has "ResolutionX: ${size%x*}" || ! cfg_has "ResolutionY: ${size#*x}"; then
    fail "lba2.cfg does not hold the size the row ended on, $size"
fi

# 2b. A size off the list, below all of it (a console or --resolution size): Right goes to the
#     smallest size larger, 640x480, and the trace says so; Left goes round to the largest, and
#     Right from there round to the first, 640x480 again.
play 512x384 English "$OPEN; key right 2; wait 30 polls; $BACK"
[ "$(sets)" = "resolution=640x480 (Original)" ] || fail "Right from 512x384 set '$(sets)', want 640x480 (Original)"
play 512x384 English "$OPEN; key left 2; wait 30 polls; key right 2; wait 30 polls; $BACK"
steps=$(sets)
largest=${steps%%,*}
largest=${largest#resolution=}
largest=${largest%% *}
case "$steps" in
resolution=*,"resolution=640x480 (Original)") ;;
*) fail "Left then Right from 512x384 set '$steps', want the largest size, then 640x480 (Original)" ;;
esac
[ "${largest#*x}" -ge "${size#*x}" ] && [ "$largest" != 640x480 ] \
    || fail "Left from 512x384 went to $largest, not round to the largest size (at least $size)"

# 3. The rows below: Right on Renderer, Enter on Vsync, Enter on Frame rate, Right three times
#    round Texture filter and Left once, Enter on Dithered shading, Right on Scaling. Fullscreen
#    is left alone. Frame rate's set line reads the game's own count back (the console's `fps`),
#    and lba2.cfg is left without it.
fs=""
[ "$window" = no ] || fs="$(to down Fullscreen)"
step() { printf 'key %s 2; wait 10 polls; ' "$1"; } # step <key>: on the row, and let it settle
play 640x480 English "$OPEN; $(to down Renderer)$(step right)$fs$(to down Vsync)$(step enter)\
$(to down "Frame rate")$(step enter)$(to down "Texture filter")$(step right)$(step right)$(step right)$(step left)\
$(to down "Dithered shading")$(step enter)$(to down Scaling)$(step right)$BACK"
want="vsync=Off,fps=On,texture_filter=Horizontal,texture_filter=Bilinear,texture_filter=Off,texture_filter=Bilinear"
want="$want,dither=On,scaling=Linear"
[ "$(sets)" = "$want" ] || fail "the rows below Resolution set '$(sets)', want '$want'"
for kv in "VSync: 0" "Renderer: 0" "TextureFilter: 2" "DitherShading: 1" "PresentFilter: 1"; do
    cfg_has "$kv" || fail "lba2.cfg does not hold $kv"
done
! tr -d '\r' <"$CFG" | grep -qiE '^(fps|debugfps|framerate)' || fail "lba2.cfg keeps Frame rate; it is off at every start"

# 4. The page reached from the hub before the capture's frame, in every Text language.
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

pass "the page's rows come round saying their help (Fullscreen: $window), Resolution steps in place to $next and back, the rows below step and lba2.cfg keeps them, $captures captures"
