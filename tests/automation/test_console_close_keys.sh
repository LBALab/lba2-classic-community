#!/usr/bin/env bash
# The key that closes the console does nothing in the game until it is pressed again (#723).
#
# A command that closes the console is run with Enter, and Enter is still down when the game has
# the input back, where it is Center camera. Escape on the empty line is the menu's key there, and
# the pad's D-pad the spells'. Every run here holds the closing key 10 polls, as a player does,
# and then presses it again: that press has to act, or the first doing nothing would show nothing.
#
#   1. `cube 42` typed with the camera panned and tilted. The change of scene keeps both, and so
#      does the Enter that ordered it; Enter again centres the view. Recorded, the session replays
#      to the same state, though a replay opens no console.
#   2. Escape in play opens no menu. Over Options, the original's and the new menu's, it leaves
#      the menu where it is.
#   3. The D-pad's Down, which is the jetpack, closes the console and puts no jetpack on.
#
# `key` reaches the console as the keyboard does: an event, with the character it types.
# Tier: medium
TESTNAME=console_close_keys
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# close <key>: F12 opens the console, <key> closes it 20 polls on, held 10, and is pressed again.
close() { printf 'key 69 2; key %s 10 20; wait 50 polls; %s; key %s 3; wait 20 polls; %s; exit' "$1" "$2" "$1" "$2"; }
# said <log> <word>: what the console answered to that command, the two times it was asked.
said() { tr -d '\r' <"$1" | sed -n "s/^\[control\] $2 *[:=] *//p" | paste -sd'|' -; }

# 1. "cube 42", a key every 3 polls, then Enter; Enter again when the scene has changed.
TYPED=""
at=6
for sc in 6 24 5 8 44 33 31; do
    TYPED="$TYPED; key $sc 2 $at"
    at=$((at + 3))
done
ctl_headless --load "$CAM_SAVE" --fixed-dt 16 --record "$tmp/typed.rec" \
    --exec "cam_follow 1; $CAM_PLAIN; cam_scene_carry 1" --exec-at 20 "cube 42" \
    --exec-at 60 "camnudge 20 8 10" --exec-at 100 "dumpstate $(engine_path "$tmp/player.json")" \
    --exec-at 101 "key 69 2$TYPED; key enter 10 $((at + 3))" \
    --exec-at 150 "dumpstate $(engine_path "$tmp/held.json")" --exec-at 151 "key enter 3" \
    --tick 200 --dump-state "$tmp/again.json" --exit >"$tmp/typed.log" 2>&1 || fail "the typed run returned non-zero"
[ "$(grep -c 'Cube 42 (change on next frame)' "$tmp/typed.log")" = 2 ] ||
    fail "the command typed at the console did not run"
view() { jget "$tmp/$1.json" "'pan %d pitch %d' % (d['camera']['add_beta'], d['camera']['alpha'])"; }
[ "$(view player)" != "pan 0 pitch 300" ] || fail "the camera was not turned, so this measures nothing"
[ "$(view held)" = "$(view player)" ] ||
    fail "the Enter that ran the command took the view from $(view player) to $(view held)"
[ "$(view again)" = "pan 0 pitch 300" ] || fail "Enter pressed again left the view at $(view again), not centred"
ctl_headless --load "$CAM_SAVE" --fixed-dt 16 --replay "$tmp/typed.rec" --tick 400 --exit >"$tmp/replay.log" 2>&1 ||
    fail "the replay returned non-zero"
grep -q 'replay ended.*first hash mismatch -1' "$tmp/replay.log" ||
    fail "the session does not replay: $(grep -m1 'replay ended' "$tmp/replay.log" || echo 'the replay said nothing')"

# 2. Escape on the empty line.
esc() { # esc <name> <what comes first> <what is on screen after the closing Escape, and after the next>
    ctl_headless --load "$CAM_SAVE" --fixed-dt 16 --exec-at 20 "$2; $(close esc onscreen)" --tick 200 --exit \
        >"$tmp/$1.log" 2>&1 || fail "$1: the run returned non-zero"
    got="$(said "$tmp/$1.log" onscreen)"
    [ "$got" = "$3" ] || fail "$1: Escape closed the console and went on to '$got', want '$3'"
}
esc play "menu_system 0" "play|title, cursor Resume Game"
esc options "menu_system 0; key 61 3; waitfor gamemenu" "gamemenu, cursor Return to the game|play"
esc new_options "menu_system 1; key 61 3; waitfor menu Options" "menu Options, cursor Language and interface|play"

# 3. A pad's button; the save's hero has the jetpack.
ctl_headless --load "$CAM_SAVE" --fixed-dt 16 --exec-at 20 "$(close 1036 behaviour)" --tick 200 --exit \
    >"$tmp/pad.log" 2>&1 || fail "pad: the run returned non-zero"
got="$(said "$tmp/pad.log" behaviour)"
[ "$got" = "1|8" ] || fail "D-pad Down closed the console and the behaviour went '$got', want '1|8' (sporty, then the jetpack)"

pass "Enter, Escape and a pad button close the console and act in the game only when pressed again; the session replays"
