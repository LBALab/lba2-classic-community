#!/usr/bin/env bash
# The new menu's Controls and camera page (SOURCES/OPTIONS/, docs/plan/MENU_PLAN.md M2), walked by
# its keys from play. `menu_system 1` makes Options open the hub; Controls and camera is the row
# below Sound.
#
#   1. Enter opens the page; Keys and buttons, the three cameras, and the invert and speed rows of
#      the mouse and of the stick come round, each saying its help (MENU_HELP.TSV). Without the
#      Auto camera those four say what they need and take no key; the stick's need a pad as well,
#      and light up as one is plugged in. With no mouse, the mouse's are not there.
#   2. Outdoors camera steps Original, Auto and back, Indoors camera to Auto and Movie camera
#      off, as today's Camera and Advanced options rows do, and lba2.cfg keeps each under
#      today's keys (FollowCamera, FollowCameraInterior, AllCameras). Twinsen's row is there
#      only while Indoors camera is on Auto: from the step there on, and gone after the step back.
#      Invert steps through Off, Up/down, Left/right and Both; a speed sets both axes, goes round, shows Custom while they
#      differ, and joins them on a step. The two devices keep values of their own.
#   3. Enter on Keys and buttons opens its page (test_menu_keys.sh), and Esc comes back to the row.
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
trap 'rm -f "$OUT" "${out:-}"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# play <resolution> <language> <console commands> [walk]: the commands run once the save has
# settled. A walk is a script of its own, for a menu one of the commands opens (`ui`): that
# command holds the commands' script until the menu closes, and the walk steps through it.
# What is connected is said here, not found: a phone has no mouse until one moves.
DEVICES="devices pad none; devices mouse present"
play() {
    local walkargs=()
    [ -n "${4:-}" ] && walkargs=(--exec "$4")
    rm -f "$LOG" "$CFG"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless --no-autosave --language "$2" \
        --resolution "$1" --vsync on ${NO_PACE[@]+"${NO_PACE[@]}"} --load "$(engine_path "$SAVE")" \
        --exec-at 60 "menutrace 1; menu_system 1; $DEVICES; $3" ${walkargs[@]+"${walkargs[@]}"} --fixed-dt 16 --tick 400 --exit >"$OUT" 2>&1 \
        || fail "run '$3' at $1 in $2 returned non-zero"
    ! grep -q -- '--language: invalid' "$OUT" || fail "--language $2 was refused"
    ! grep '^\[INFO\] menu: problem' "$LOG" || fail "the menu traced a problem"
    grep -q '\[INFO\] menu: open page=Controls and camera' "$LOG" \
        || fail "Down and Enter on the hub did not open Controls and camera at $1"
}
PAGE="Controls and camera"
# Each key waits for the menu to get where it leads: to <key> <row>; into <page>; step <key>, on
# the row.
to() { printf 'key %s 2; waitfor cursor %s; ' "$1" "$2"; }
into() { printf 'key enter 2; waitfor menu %s' "$1"; }
step() { printf 'key %s 2; waitfor menu %s; ' "$1" "$PAGE"; }
# The hub's fourth row.
HUB="waitfor menu Options; $(to down "Display and graphics")$(to down Sound)$(to down "$PAGE")$(into "$PAGE")"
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
# The trace's lines from the page's opening on, but the voice's, the cursor's and the window's.
events() {
    awk -v page="$PAGE" '!open { if ($0 == "[INFO] menu: open page=" page) open = 1; next }
        /^\[INFO\] menu: / && !/ (say|cursor|view) / { sub(/^\[INFO\] menu: /, ""); print }' "$LOG"
}

# 1. The page's rows, Down held until it comes round, and the hub's help for the page.
play 640x480 English "$OPEN; key down 60; waitfor menu $PAGE; $BACK"
rows=$(walk | paste -sd, -)
want="Outdoors camera,Indoors camera,Movie camera,Invert mouse,Mouse speed,Invert stick,Stick speed,Keys and buttons"
[ "$rows" = "$want" ] || fail "the page's rows came '$rows', want '$want'"
grep -qF "menu: say $(help_en MENU_HELP_CONTROLS_CAMERA)" "$LOG" || fail "the hub's row did not say MENU_HELP_CONTROLS_CAMERA"
says "Keys and buttons" MENU_HELP_KEYS_BUTTONS
says "Outdoors camera" MENU_HELP_CAM_OUT
says "Indoors camera" MENU_HELP_CAM_IN
says "Movie camera" MENU_HELP_MOVIE_CAM
says "Invert mouse" MENU_HELP_NEEDS_AUTO_CAMERA
# Mouse speed and Stick speed need the same: the line stays up, and is not said again.
says "Invert stick" MENU_HELP_NEEDS_PAD_AUTO_CAMERA
# With the Auto camera the mouse's rows say what they do, and with a pad the stick's.
play 640x480 English "cam_follow 1; $OPEN; key down 60; waitfor menu $PAGE; $BACK"
says "Invert mouse" MENU_HELP_INVERT_MOUSE
says "Mouse speed" MENU_HELP_MOUSE_SPEED
says "Invert stick" MENU_HELP_NEEDS_PAD_AUTO_CAMERA
play 640x480 English "cam_follow 1; devices pad nintendo; $OPEN; key down 60; waitfor menu $PAGE; $BACK"
says "Invert stick" MENU_HELP_INVERT_STICK
says "Stick speed" MENU_HELP_STICK_SPEED
play 640x480 English "devices mouse none; $OPEN; key down 60; waitfor menu $PAGE; $BACK"
rows=$(walk | paste -sd, -)
want="Outdoors camera,Indoors camera,Movie camera,Invert stick,Stick speed,Keys and buttons"
[ "$rows" = "$want" ] || fail "with no mouse the page's rows came '$rows', want '$want'"
# A device whose camera is switched off on More options has no rows.
play 640x480 English "cam_mouse 0; cam_stick_analog 0; $OPEN; key down 60; waitfor menu $PAGE; $BACK"
rows=$(walk | paste -sd, -)
want="Outdoors camera,Indoors camera,Movie camera,Keys and buttons"
[ "$rows" = "$want" ] || fail "with neither turning the camera the page's rows came '$rows', want '$want'"

play 640x480 English "cam_interior 1; $OPEN; key down 75; waitfor menu $PAGE; $BACK"
rows=$(walk | paste -sd, -)
want="Outdoors camera,Indoors camera,Indoors view,Movie camera,Invert mouse,Mouse speed,Invert stick,Stick speed,Keys and buttons"
[ "$rows" = "$want" ] || fail "with Indoors camera on Auto the page's rows came '$rows', want '$want'"
says "Indoors view" MENU_HELP_CAM_LOOK

# 2. Right, Left, Right on Outdoors camera, Right on Indoors camera, Right, Left, Left on
#    Indoors view, Enter on Movie camera.
play 640x480 English "$OPEN; $(to down "Outdoors camera")$(step right)$(step left)$(step right)\
$(to down "Indoors camera")$(step right)$(to down "Indoors view")$(step right)$(step left)$(step left)\
$(to down "Movie camera")$(step enter)$BACK"
want="cam_out=Auto,cam_out=Original,cam_out=Auto,cam_in=Auto,cam_look=Top left,cam_look=Middle,cam_look=Bottom right,movie_cam=Off"
[ "$(sets)" = "$want" ] || fail "the camera rows set '$(sets)', want '$want'"
for kv in "FollowCamera: 1" "FollowCameraInterior: 1" "FollowCamInteriorLook: 4" "AllCameras: 0"; do
    cfg_has "$kv" || fail "lba2.cfg does not hold $kv"
done
play 640x480 English "$OPEN; $(to down "Outdoors camera")$(to down "Indoors camera")$(step right)$(step left)\
$(to down "Movie camera")$BACK"
[ "$(sets)" = "cam_in=Auto,cam_in=Original" ] || fail "Indoors camera there and back set '$(sets)'"
# The camera rows, from the bottom of the page up. Stick speed is 5 on a fresh install, Mouse
# speed 4; the stick's axes are set apart first.
UP="$(to up "Stick speed")"
play 640x480 English "cam_follow 1; devices pad xbox; cam_stick_y 9; $OPEN; $UP$(step right)$(step right)\
$(to up "Invert stick")$(step right)$(step right)$(step right)$(step right)$(step left)$BACK"
want="stick_speed=5,stick_speed=6,stick_invert=Up/down,stick_invert=Left/right,stick_invert=Both,stick_invert=Off,stick_invert=Both"
[ "$(sets)" = "$want" ] || fail "the stick rows set '$(sets)', want '$want'"
for kv in "GamepadCameraSensX: 6" "GamepadCameraSensY: 6" "GamepadCameraInvertX: 1" "GamepadCameraInvertY: 1" \
    "MouseSensitivityX: 4" "MouseInvertX: 0" "MouseInvertY: 0"; do
    cfg_has "$kv" || fail "lba2.cfg does not hold $kv"
done
play 640x480 English "cam_follow 1; $OPEN; $(to up "Stick speed")$(to up "Invert stick")$(to up "Mouse speed")\
$(step left)$(step left)$(step left)$(step left)$(step enter)$(to up "Invert mouse")$(step enter)$(step enter)$BACK"
want="mouse_speed=3,mouse_speed=2,mouse_speed=1,mouse_speed=10,mouse_speed=1,mouse_invert=Up/down,mouse_invert=Left/right"
[ "$(sets)" = "$want" ] || fail "the mouse rows set '$(sets)', want '$want'"
for kv in "MouseSensitivityX: 1" "MouseSensitivityY: 1" "MouseInvertX: 1" "MouseInvertY: 0" \
    "GamepadCameraSensX: 5" "GamepadCameraInvertX: 0" "GamepadCameraInvertY: 0"; do
    cfg_has "$kv" || fail "lba2.cfg does not hold $kv"
done
# Dimmed they take no key: without a pad, then with one but the Original camera. A pad plugged
# in on the open page lights the stick's rows, and one pulled out dims them.
play 640x480 English "cam_follow 1; $OPEN; $UP$(step right)$(step enter)devices pad playstation; $(step right)\
devices pad none; $(step right)$BACK"
[ "$(sets)" = "stick_speed=6" ] || fail "Stick speed with a pad coming and going set '$(sets)', want 'stick_speed=6'"
play 640x480 English "cam_follow 0; devices pad xbox; $OPEN; $UP$(step right)$(to up "Invert stick")$(step right)\
$(to up "Mouse speed")$(step right)$(to up "Invert mouse")$(step enter)$BACK"
[ -z "$(sets)" ] || fail "with the Original camera the mouse and stick rows set '$(sets)'"

# 3. Enter on Keys and buttons, and Esc back to its row.
play 640x480 English "$OPEN; key enter 2; waitfor menu Keys and buttons; key esc 2; waitfor menu $PAGE; $(to down "Outdoors camera")$BACK"
got=$(events | paste -sd, -)
want="open page=Keys and buttons,close page=Keys and buttons,close page=Controls and camera,close options"
[ "${got/device Keyboard,/}" = "$want" ] || fail "Enter on Keys and buttons traced '$got', want '$want'"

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

pass "the page's rows come round saying their help, the camera, mouse and stick rows step and lba2.cfg keeps them, dimmed ones take no key, Keys and buttons opens and comes back, $captures captures"
