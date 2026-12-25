#!/usr/bin/env bash
# The new menu's prompts name the pad in the player's hands (#371): its own buttons, after a press
# on it or when it opened the menu, and the keys once a key is pressed.
#
# Which prompts a row has is host-tested (tests/menu_prompts); this is what the menu draws of them,
# as `menutrace` says it ("menu: legend [A] Open  [B] Back"). Button names, on Controls and camera,
# holds one kind's names for a pad that is marked otherwise than it says. A pad is walked with the
# buttons the prompts name, so a name on the wrong button fails here too.
# Tier: small
TESTNAME=menu_prompts
. "$(dirname "$0")/lib.sh"
precheck
SAVES="$REPO/tests/savegame/corpus/saves/steam_classic_2023"
[ -f "$SAVES/Anon1.LBA" ] && [ -f "$SAVES/Pearl.LBA" ] || skip "fixture saves missing in $SAVES"
trap '_lib_cleanup' EXIT
LOG="$(user_dir)/adeline.log"
mkdir -p "$(user_dir)/save"
cp "$SAVES/Anon1.LBA" "$SAVES/Pearl.LBA" "$(user_dir)/save/"

# K_GAMEPAD_DPAD_UP, _DOWN, _RIGHT, K_GAMEPAD_A, _B, _START
UP=1035 DOWN=1036 RIGHT=1038 SOUTH=1024 EAST=1025 START=1030
SHOWN="wait 4 polls"

prompts() { # prompts <what> <script> <want, a prompt line each>: the lines the menu drew, in order
    local got want
    rm -f "$LOG" "$(user_dir)/lba2.cfg"
    ctl --language English --resolution 640x480 --fixed-dt 16 --load Anon1 --exec "menutrace 1; menu_system 1" \
        --exec-at 40 "$2" --tick 200 --exit >"$(user_dir)/out" 2>&1 ||
        fail "$1: the run returned non-zero: $(grep -m1 'never finished\|stopped short' "$(user_dir)/out")"
    got="$(sed -n 's/^\[INFO\] menu: legend //p' "$LOG" | tr -d '\r')"
    want="$(printf '%s\n' "${@:3}")"
    [ "$got" = "$want" ] || fail "$1: the prompts were
$got
want
$want"
}

GAME_MENU="waitfor menu Game menu; $SHOWN"
PADS="devices pad xbox; key esc 2; $GAME_MENU"
for kind in xbox playstation nintendo other; do
    PADS="$PADS; devices pad $kind; key $DOWN 2; waitfor cursor New Game; $SHOWN; key up 2; waitfor cursor Resume Game; $SHOWN"
done
KEYS="[Enter] Choose  [Esc] Resume"
prompts "a key, then each kind of pad, a key after each" \
    "$PADS; key esc 2; waitfor play" \
    "$KEYS" "[A] Choose  [B] Resume" \
    "$KEYS" "[Cross] Choose  [Circle] Resume" \
    "$KEYS" "[B] Choose  [A] Resume" \
    "$KEYS" "[A] Choose  [B] Resume" "$KEYS"

prompts "the pad's Start opens the menu, and the pad walks it" \
    "devices pad playstation; key $START 2; $GAME_MENU; key $DOWN 2; waitfor cursor New Game;
     key $DOWN 2; waitfor cursor Load Game; $SHOWN; key $SOUTH 2; waitfor menu Load game; $SHOWN;
     key $UP 2; $SHOWN; key $EAST 2; $GAME_MENU; key $EAST 2; waitfor play; wait 10;
     input_keyboard 1; key esc 2; $GAME_MENU; key esc 2; waitfor play" \
    "[Cross] Choose  [Circle] Resume" \
    "[Cross] Open  [Circle] Resume" \
    "[Cross] Load  [Square] Delete  [Circle] Back" \
    "[Cross] Open  [Circle] Resume" \
    "[Enter] Choose  [Esc] Resume"

HUB="key $UP 2; waitfor cursor Quit; key $UP 2; waitfor cursor Options Menu; $SHOWN; key $SOUTH 2; waitfor menu Options"
for row in "Display and graphics" Sound "Controls and camera"; do HUB="$HUB; key $DOWN 2; waitfor cursor $row"; done
prompts "Button names set to PlayStation, for a pad that says it is an Xbox one" \
    "devices pad xbox; key $START 2; $GAME_MENU; $HUB; key $SOUTH 2; waitfor menu Controls and camera; $SHOWN;
     key $DOWN 2; waitfor cursor Button names; $SHOWN; key $RIGHT 2; $SHOWN; key $RIGHT 2; $SHOWN;
     key $EAST 2; waitfor menu Options; $SHOWN; key $EAST 2; $GAME_MENU; key $EAST 2; waitfor play" \
    "[A] Choose  [B] Resume" \
    "[A] Open  [B] Resume" \
    "[A] Open  [B] Back" \
    "[<>/A] Change  [B] Back" \
    "[<>/Cross] Change  [Circle] Back" \
    "[Cross] Open  [Circle] Back" \
    "[Cross] Open  [Circle] Resume"
tr -d '\r' <"$(user_dir)/lba2.cfg" | grep -qx 'MenuButtonNames: 2' || fail "lba2.cfg does not hold MenuButtonNames: 2"

pass "the prompts name the keys, or the pad's own buttons, by what was used last"
