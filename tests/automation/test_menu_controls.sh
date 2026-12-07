#!/usr/bin/env bash
# The new menu's Controls and camera page (SOURCES/OPTIONS/, docs/plan/MENU_PLAN.md M2), walked by
# its keys from play. `menu_system 1` makes Options open the hub; Controls and camera is the row
# below Sound.
#
#   1. Enter opens the page; Keys and buttons, Outdoors camera, Indoors camera and Movie camera
#      come round, each saying its help (MENU_HELP.TSV).
#   2. Outdoors camera steps Classic, Auto and back, Indoors camera to Follow and Movie camera
#      off, as today's Camera and Advanced options rows do, and lba2.cfg keeps each under
#      today's keys (FollowCamera, FollowCameraInterior, AllCameras).
#   3. Enter on Keys and buttons opens today's Controller page, which takes the keys until Esc
#      leaves it, back on the Controls and camera page with the cursor where it was. A capture
#      armed before is taken on the Controller page: the frame shown is the frame drawn, and it
#      is today's Controller page, opened from today's Options, pixel for pixel but for the
#      selected row's plasma band.
#   4. The page is captured whole in the six Text languages at 1920x1080 and in English at
#      640x480, the frame shown the frame drawn.
#
# No run may trace a "problem" line.
# Tier: medium
TESTNAME=menu_controls
. "$(dirname "$0")/lib.sh"
precheck
export LC_ALL=C # the log holds the game font's CP850 too; every match here is by bytes

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
LOG="$(user_dir)/adeline.log"
CFG="$(user_dir)/lba2.cfg"
cfg_has() { tr -d '\r' <"$CFG" | grep -qx "$1"; } # lba2.cfg is written with CRLF line ends
OUT="$(mktemp_ext .txt)"
trap 'rm -f "$OUT" "${shot:-}" "${today:-}" "${out:-}"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# play <resolution> <language> <console commands>: the commands run once the save has settled.
# MENU=0 runs today's menu instead.
play() {
    rm -f "$LOG" "$CFG"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless --no-autosave --language "$2" \
        --resolution "$1" --vsync on ${NO_PACE[@]+"${NO_PACE[@]}"} --load "$(engine_path "$SAVE")" \
        --exec-at 60 "menutrace 1; menu_system ${MENU:-1}; $3" --fixed-dt 16 --tick 400 --exit >"$OUT" 2>&1 \
        || fail "run '$3' at $1 in $2 returned non-zero"
    ! grep -q -- '--language: invalid' "$OUT" || fail "--language $2 was refused"
    [ "${MENU:-1}" = 1 ] || return 0
    ! grep '^\[INFO\] menu: problem' "$LOG" || fail "the menu traced a problem"
    grep -q '\[INFO\] menu: open page=Controls and camera' "$LOG" \
        || fail "Down and Enter on the hub did not open Controls and camera at $1"
}
PAGE="Controls and camera"
# Options, then the hub's fourth row, all before frame 20: a capture armed with them is due later.
OPEN="key 61 3; key down 2 6; key down 2 10; key down 2 14; key enter 2 18"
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
# The trace's lines from the page's opening on, but the voice's, the cursor's and the window's.
events() {
    awk -v page="$PAGE" '!open { if ($0 == "[INFO] menu: open page=" page) open = 1; next }
        /^\[INFO\] menu: / && !/ (say|cursor|view) / { sub(/^\[INFO\] menu: /, ""); print }' "$LOG"
}

# 1. The page's rows, Down held until it comes round, and the hub's help for the page.
play 640x480 English "$OPEN; key down 60 30; key esc 2 120; key esc 2 150"
rows=$(walk | paste -sd, -)
want="Outdoors camera,Indoors camera,Movie camera,Keys and buttons"
[ "$rows" = "$want" ] || fail "the page's rows came '$rows', want '$want'"
grep -qF "menu: say $(help_en MENU_HELP_CONTROLS_CAMERA)" "$LOG" || fail "the hub's row did not say MENU_HELP_CONTROLS_CAMERA"
says "Keys and buttons" MENU_HELP_KEYS_BUTTONS
says "Outdoors camera" MENU_HELP_CAM_OUT
says "Indoors camera" MENU_HELP_CAM_IN
says "Movie camera" MENU_HELP_MOVIE_CAM

# 2. Right, Left, Right on Outdoors camera, Right on Indoors camera, Enter on Movie camera.
play 640x480 English "$OPEN; key down 2 30; key right 2 40; key left 2 50; key right 2 60; key down 2 70; \
key right 2 80; key down 2 90; key enter 2 100; key esc 2 130; key esc 2 160"
want="cam_out=Auto,cam_out=Classic,cam_out=Auto,cam_in=Follow,movie_cam=Off"
[ "$(sets)" = "$want" ] || fail "the camera rows set '$(sets)', want '$want'"
for kv in "FollowCamera: 1" "FollowCameraInterior: 1" "AllCameras: 0"; do
    cfg_has "$kv" || fail "lba2.cfg does not hold $kv"
done

# 3. Enter on Keys and buttons, with a capture armed, and Down to Configure keyboard: the
#    Controller page takes the capture and closes, as Esc would. Then Down on Controls and
#    camera, Esc to the hub and Esc out.
shot="$(mktemp_ext .png)"
play 640x480 English "$OPEN; key enter 2 22; key down 2 30; key down 2 200; key esc 2 230; key esc 2 260; \
ui menu-options $(engine_path "$shot")"
got=$(events | paste -sd, -)
want="open page=Keys and buttons,controller page,close page=Keys and buttons,close page=Controls and camera,close options"
[ "$got" = "$want" ] || { rm -f "$shot"; fail "Enter on Keys and buttons traced '$got', want '$want'"; }
[ "$(walk | head -1)" = "Outdoors camera" ] \
    || { rm -f "$shot"; fail "back from the Controller page, Down did not go from Keys and buttons to Outdoors camera"; }
# Back from it, Keys and buttons' help is still there, whole: nothing is said again before the
# cursor moves.
resaid=$(awk '/^\[INFO\] menu: controller page/ { back = 1; next } back && /^\[INFO\] menu: cursor / { exit }
    back && /^\[INFO\] menu: say / { print; exit }' "$LOG")
[ -z "$resaid" ] || fail "back from the Controller page the help was said again ('$resaid')"
grep -q 'presented_matches_rendered=1' "$OUT" \
    || { rm -f "$shot"; fail "the Controller page: the frame shown is not the frame drawn"; }
[ -s "$shot" ] || fail "no capture of the Controller page"
# Today's Controller page: Options opens on its first row, and Up comes round to Controller.
today="$(mktemp_ext .png)"
MENU=0 play 640x480 English "key 61 3; key up 2 10; key enter 2 18; key down 2 30; key esc 2 200; key esc 2 230; \
ui menu-options $(engine_path "$today")"
[ -s "$today" ] || { rm -f "$shot"; fail "no capture of today's Controller page"; }
band=46,211,550,50 # Configure keyboard's row, where the plasma's phase differs
a=$(python3 "$REPO/scripts/dev/png_hash.py" "$shot" --exclude "$band")
b=$(python3 "$REPO/scripts/dev/png_hash.py" "$today" --exclude "$band")
rm -f "$shot" "$today"
[ -n "$a" ] && [ "$a" = "$b" ] || fail "Keys and buttons did not show today's Controller page ($a, today's $b)"
# Esc leaves it as well, and only it.
play 640x480 English "$OPEN; key enter 2 22; key esc 2 40; key esc 2 70; key esc 2 100"
got=$(events | paste -sd, -)
[ "$got" = "$want" ] || fail "Esc on the Controller page traced '$got', want '$want'"

# 4. The page reached from the hub before the capture's frame, in every Text language.
captures=0
for spot in 640x480:EN 1920x1080:EN 1920x1080:FR 1920x1080:DE 1920x1080:SP 1920x1080:IT 1920x1080:PO; do
    res=${spot%%:*} lang=${spot#*:}
    out="$(mktemp_ext .png)"
    play "$res" "$lang" "$OPEN; ui menu-options $(engine_path "$out")"
    grep -q 'presented_matches_rendered=1' "$OUT" \
        || { rm -f "$out"; fail "the page at $res in $lang: the frame shown is not the frame drawn"; }
    [ -s "$out" ] || fail "no capture of the page at $res in $lang"
    rm -f "$out"
    captures=$((captures + 1))
done

pass "the page's rows come round saying their help, the camera rows step and lba2.cfg keeps them, Keys and buttons opens today's Controller page and comes back, $captures captures"
