#!/usr/bin/env bash
# The left stick steps a row of the new menu once a push, as it springs back too.
#
# A stick let go springs past the centre for a few polls. The menu took that for a press the other
# way, so a value stepped right went straight back, and a lean while moving changed the row the
# cursor came to. The decision is host-tested (tests/menu_stick); this is that the menu asks it.
# Tier: small
TESTNAME=menu_stick
. "$(dirname "$0")/lib.sh"
precheck
need_save

LOG="$(user_dir)/adeline.log"
trap '_lib_cleanup' EXIT
UP=1039 LEFT=1041 RIGHT=1042 DPAD_LEFT=1037 DPAD_RIGHT=1038 # K_GAMEPAD_LSTICK_*, K_GAMEPAD_DPAD_*
HUB="key 61 3; waitfor menu Options"
page="Controls and camera"
for row in "Display and graphics" Sound "$page"; do HUB="$HUB; key down 2; waitfor cursor $row"; done
HUB="$HUB; key enter 2; waitfor menu $page; key up 2; waitfor cursor Stick speed"
BACK="key esc 2; waitfor menu Options; key esc 2; waitfor play"

sets() { # sets <keys>: the rows set
    rm -f "$LOG" "$(user_dir)/lba2.cfg"
    ctl --fixed-dt 16 --load "$LBA2_TEST_SAVE" --exec "menutrace 1; menu_system 1; cam_follow 1; devices pad xbox" \
        --exec-at 40 "$HUB; $1; wait 30 polls; $BACK" --tick 300 --exit >"$(user_dir)/out" 2>&1 ||
        fail "the run returned non-zero: $(grep -m1 'never finished\|stopped short' "$(user_dir)/out")"
    sed -n 's/^\[INFO\] menu: set //p' "$LOG" | paste -sd, -
}
is() { # is <what> <keys> <want>
    local got
    got="$(sets "$2")" || exit 1
    [ "$got" = "$3" ] || fail "$1: set '$got', want '$3'"
}

# `key <code> <polls> <after>`: held for so many polls, so many polls from now.
is "a push right that springs left" "key $RIGHT 10; key $LEFT 2 10" "stick_speed=6"
is "a spring that comes back right" "key $RIGHT 10; key $LEFT 2 10; key $RIGHT 1 12" "stick_speed=6"
is "a push up that leans left, onto Invert stick" "key $UP 10; key $LEFT 2 8; key $LEFT 1 10" ""
is "a push right, then one left" "key $RIGHT 4; key $LEFT 4 12" "stick_speed=6,stick_speed=5"
is "the d-pad, which has no spring" "key $DPAD_RIGHT 4; key $DPAD_LEFT 4 4" "stick_speed=6,stick_speed=5"
got="$(sets "key $RIGHT 60")" || exit 1
case "$got" in stick_speed=6,stick_speed=7,*) ;; *) fail "a push held did not repeat: set '$got'" ;; esac
pass "a spring back and a lean press nothing, two pushes press twice, one held repeats"
