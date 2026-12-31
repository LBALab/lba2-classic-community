#!/usr/bin/env bash
# What gfx_interp must never draw as a movement.
#
# With the setting on, a frame between two simulation steps draws the actors and the view between
# where the last two steps left them. That is right for what went from the one place to the other and
# wrong for what was put there: drawn as a movement, a hero who changes scene slides across it, and a
# cut of the camera is a smear. Each case here makes one such jump while he runs or while the camera
# turns, at --fixed-dt 4, and asks for the frames from that step on, until the next: every one has to
# have him, or the view, at the new place, the first one included.
#
#   teleport    far, and near enough to be taken for a movement by its length
#   scene       a scene change
#   load        a save loaded in the game
#   animation   a new animation that starts from another place, as he climbs up a ledge
#   recentre    the camera's cut: the recentre key with the Auto camera turned away
#   camera zone the camera's other cut: a scripted shot that takes the view
#
# Each run has to have frames drawn between two steps as well, or the case proves nothing, and for the
# camera's cuts the run with the setting off says where the view goes.
#
# The last case is about the other direction, the picture getting into the simulation: a ball of the
# car's gun starts at a point of the car as it was last drawn, so the frame that places it has to be
# one that draws the car where it is.
#
# Local-only: needs retail data, a build and the tracked corpus saves.
# Tier: medium
TESTNAME=render_interp_cuts
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/interplib.sh"
interp_precheck "Desert Island" "Hacienda" "Wannies fragment" "Race"

work="$(mktemp -d -t lba2-render-cuts-XXXXXX)"
trap 'rm -rf "$work"' EXIT

# smooth_too <case> <run folder> -- the run has frames between two steps.
smooth_too() {
    local n
    n="$(interp_ask between "$2")"
    [ "$n" -ge 5 ] || fail "$1: only $n frames are drawn between two steps: the case proves nothing"
}

# at_once <case> <run folder> <least distance> <first frame> -- he is drawn at the new place at once.
at_once() {
    local jump shown wrong
    smooth_too "$1" "$2"
    read -r jump shown wrong <<< "$(interp_ask putat "$2" "$3" "$4")"
    [ "$jump" != none ] || fail "$1: he is not put anywhere: this run no longer has the case"
    [ "$wrong" -eq 0 ] || fail "$1: put $jump units away, he is drawn elsewhere on $wrong of the $shown frames that follow"
    echo "  $1: $jump units, drawn there at once on $shown frame(s)"
}

RUN="behaviour 1"

# On frame 100, which has a step, and on 102, which has none: he is at the new place before the next step.
for at in 100 102; do
    interp_run "$work/far$at" "Desert Island" 1 "$RUN" --fixed-dt 4 --tick 130 \
        --exec-at 50 "input up 1000" --exec-at "$at" "teleport 16000 492 14849"
    at_once "teleport far, frame $at" "$work/far$at" 1500 95

    interp_run "$work/near$at" "Desert Island" 1 "$RUN" --fixed-dt 4 --tick 130 \
        --exec-at 50 "input up 1000" --exec-at "$at" "teleport 13900 1360 14500"
    at_once "teleport near, frame $at" "$work/near$at" 200 95
done

interp_run "$work/scene" "Desert Island" 1 "$RUN" --fixed-dt 4 --tick 140 \
    --exec-at 50 "input up 1000" --exec-at 101 "cube 42"
at_once "scene" "$work/scene" 200 95

interp_run "$work/load" "Desert Island" 1 "$RUN" --fixed-dt 4 --tick 170 \
    --exec-at 40 "savebug a" --exec-at 50 "input up 1000" --exec-at 131 "loadbug a"
at_once "load" "$work/load" 200 125

interp_run "$work/anim" "Hacienda" 1 \
    "$RUN; godmode 1; input seq 5:up:40/45:up+action:15/70:up+throw:30/110:esquive:4/125:down:25/155:up+left:40/200:action:10/220:up:100/325:up+action:10/340:right:20/365:up:200" \
    --fixed-dt 4 --tick 2240
at_once "animation" "$work/anim" 128 100

# cut_at_once <case> <first frame> <least pixels> <save> <commands> [engine args...]
cut_at_once() {
    local name="$1" from="$2" least="$3" save="$4" cmds="$5" on jump shown wrong
    shift 5
    for on in 0 1; do
        interp_run "$work/$name$on" "$save" "$on" "$cmds" --fixed-dt 4 "$@"
    done
    smooth_too "$name" "$work/${name}1"
    read -r jump shown wrong <<< "$(interp_ask cutat "$work/${name}0" "$work/${name}1" "$least" "$from")"
    [ "$jump" != none ] || fail "$name: the camera makes no cut: this run no longer has the case"
    [ "$wrong" -eq 0 ] || fail "$name: the view cuts by $jump pixels and is elsewhere on $wrong of the $shown frames that follow"
    echo "  $name: the view cuts by $jump pixels, drawn there at once on $shown frame(s)"
}

# The camera is turned from frame 60; the key (I_RETURN) puts it back behind him.
cut_at_once "recentre" 95 60 "Desert Island" "$RUN; cam_follow 1" --tick 200 \
    --exec-at 50 "input up 1000" --exec-at 60 "camnudge 600 0" --exec-at 100 "input 0x200 8"

# The covered bridge of test_camzone_blend.sh, with the blend into its shot switched off.
cut_at_once "camera zone" 500 60 "Wannies fragment" "cube 97" --tick 640 \
    --exec-at 60 "cam_follow 1; cam_hold_angle 1; settings_before cam_" \
    --exec-at 80 "teleport 10000 2500 15600 1024" --exec-at 400 "input up 60"

# The car's gun, fired as it drives and turns: the same balls with the setting on and off, all the way.
looks=()
for t in $(seq 100 40 660); do looks+=(--exec-at "$t" "scenelist"); done
for on in 0 1; do
    interp_run "$work/ball$on" "Race" "$on" \
        "weapon 1; vargame 1 1; magic; input seq 10:up:60/70:up+left+throw:60" \
        --fixed-dt 4 --tick 700 "${looks[@]}"
    grep -oE 'extra +[0-9]+ .*pos=\([^)]*\)' "$work/ball$on/out.txt" > "$work/ball$on.txt"
done
smooth_too "ball" "$work/ball1"
[ "$(wc -l < "$work/ball0.txt")" -ge 5 ] || fail "ball: the car fires nothing: this run no longer has the case"
got="$(diff "$work/ball0.txt" "$work/ball1.txt" | grep -m 2 '^[<>]' | tr '\n' ' ')"
[ -z "$got" ] || fail "ball: it flies another way with the setting on: $got"

pass "every jump of the hero and every cut of the view is drawn at once, and a ball starts where it does with the setting off"
