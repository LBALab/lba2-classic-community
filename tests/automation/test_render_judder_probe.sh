#!/usr/bin/env bash
# Movement on a display faster than the simulation is smoother with gfx_interp, and only the picture changes.
#
# With the setting on, the frames between two simulation steps draw the actors, and the view that
# follows one, between where the last two steps left them. Without it they show the last picture again.
#
# The simulation moves in steps of 16 ms (docs/MOVEMENT_FRAMERATE.md). At --fixed-dt 4, a display of
# 240 frames a second, three frames in four have no step of their own, so a hero who runs stands still
# on them and then moves by a whole step.
#
# Two things are claimed, and each has its control here:
#
#   - The picture is smoother, under the classic camera and under the Auto camera. Under the Auto
#     camera the ground moves under him, so it has to go between two steps with him: drawing him alone
#     that way makes him shake against it more than he does with the setting off. Hence the reading of
#     him, of the ground, and of the one against the other. The control is the run with the setting off,
#     which has to show the staircase.
#   - Nothing but the picture changes. The state at the end of the run is the same to the value with
#     the setting on or off, at frames of 4, 7, 16 and 17 ms. And at 16, where every frame has a step
#     (a recording, a replay), the picture is the same too.
#
# What is not a movement, and must not be drawn as one, is test_render_interp_cuts.sh.
#
# Local-only: needs retail data, a build and the tracked corpus save.
# Tier: medium
TESTNAME=render_judder_probe
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/interplib.sh"
interp_precheck "V Jump"

work="$(mktemp -d -t lba2-render-judder-XXXXXX)"
trap 'rm -rf "$work"' EXIT

CLASSIC="cam_follow 0; behaviour 1"
AUTO="cam_follow 1; behaviour 1"

# 1. Smoother: a run over open ground, from the frame he is at full speed.
for cam in classic auto; do
    cmds="$CLASSIC"; [ "$cam" = auto ] && cmds="$AUTO"
    for on in 0 1; do
        interp_run "$work/$cam$on" "V Jump" "$on" "$cmds; input up 400" --resolution 1920x1080 --fixed-dt 4 --tick 500
    done
    read -r off_same off_hero off_ground off_rel off_step <<< "$(interp_ask smooth "$work/${cam}0" 150 500)"
    read -r on_same on_hero on_ground on_rel on_step <<< "$(interp_ask smooth "$work/${cam}1" 150 500)"
    echo "  $cam: frames that repeat his place $off_same% -> $on_same%, shake (1/100 px) of the hero $off_hero -> $on_hero," \
        "the ground $off_ground -> $on_ground, him against it $off_rel -> $on_rel"
    [ "$off_step" -gt 40 ] && [ "$off_step" -lt 200 ] && [ "$off_step" -eq "$on_step" ] \
        || fail "$cam: the longest step he makes is $off_step units off and $on_step on, not a run's: this place no longer has him running"
    [ "$off_same" -ge 70 ] \
        || fail "$cam: with the setting off $off_same% of the frames repeat his place, not three in four: there is nothing here to smooth"
    [ "$on_same" -le 5 ] || fail "$cam: with the setting on $on_same% of the frames still repeat his place"
    [ $((on_rel * 100)) -le $((off_rel * 70)) ] \
        || fail "$cam: he shakes against the ground by $on_rel hundredths of a pixel with the setting on, $off_rel with it off"
    [ "$on_hero" -le "$off_hero" ] \
        || fail "$cam: he shakes on the screen by $on_hero hundredths of a pixel with the setting on, $off_hero with it off"
    if [ "$cam" = auto ]; then
        [ "$off_ground" -ge 50 ] || fail "auto: the ground moves too little ($off_ground) to say anything about the camera"
        [ $((on_ground * 100)) -le $((off_ground * 60)) ] \
            || fail "auto: the ground shakes by $on_ground hundredths of a pixel with the setting on, $off_ground with it off: the view is not drawn between two steps"
    fi
done

# 2. The simulation is the same: running, turning, jumping, throwing the ball.
MOVES="input seq 5:up:40/45:up+left:15/60:up:30/90:action:4/100:up+right:25/125:up+throw:10/140:up:100"
for dt in 4 7 16 17; do
    for on in 0 1; do
        interp_run "$work/sim$dt-$on" "V Jump" "$on" "$AUTO; weapon 1; $MOVES" --fixed-dt "$dt" --tick $((2400 / dt))
    done
    got="$(interp_ask state "$work/sim$dt-0" "$work/sim$dt-1")"
    [ "$got" = same ] || fail "the simulation differs at --fixed-dt $dt: $got"
    between="$(interp_ask between "$work/sim$dt-1")"
    if [ "$dt" = 16 ]; then
        got="$(interp_ask trace "$work/sim$dt-0" "$work/sim$dt-1")"
        [ "$got" = same ] || fail "the picture differs at --fixed-dt 16, where every frame has a step: $got"
        [ "$between" -eq 0 ] || fail "$between frames are drawn between two steps at --fixed-dt 16"
    else
        [ "$between" -ge 20 ] || fail "only $between frames are drawn between two steps at --fixed-dt $dt: the comparison proves nothing"
    fi
done

pass "smoother under both cameras, and the same simulation at 4, 7, 16 and 17 ms a frame"
