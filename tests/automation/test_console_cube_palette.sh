#!/usr/bin/env bash
# The console's cube command shows an outdoor scene of another island in that scene's own colours.
#
# Between two outdoor scenes nothing fades: the horizon already shows the neighbour. Where the game
# itself joins two scenes whose palettes differ, a fade or a video covers the change, but `cube N`
# goes from any scene to any other, and the palette on screen has to follow.
#
# `screenshot` converts through the scene's palette whatever the window shows, so on its own it
# cannot see a stale one. `framedump` writes the frame in the palette in force. Under --fixed-dt
# the screenshot a command takes on tick N + 1 is the frame shown on tick N, so the two pictures
# of a frame have to be the same file, from the first frame of the new scene on.
#
# The island seam (42 to 43) is here to keep its other half: no fade there, so its first frame is
# already the plain scene.
# Tier: medium
TESTNAME=console_cube_palette
. "$(dirname "$0")/lib.sh"
precheck
software_renderer

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT
FRAMES=3
runs=0

jump() { # jump <from> <to> <what> [console line before the jump]
    local d out n
    runs=$((runs + 1))
    d="$tmp/$runs"
    mkdir -p "$d/user" "$d/frames"
    out=$(ctl --user-dir "$(engine_path "$d/user")" --resolution 640x480 --fixed-dt 16 \
        --exec "cube $1" --exec-at 15 "${4:-status}" \
        --exec-at 20 "cube $2; framedump $(engine_path "$d/frames")" \
        --exec-at 22 "screenshot $(engine_path "$d/1.png")" \
        --exec-at 23 "screenshot $(engine_path "$d/2.png")" \
        --exec-at 24 "screenshot $(engine_path "$d/3.png")" \
        --exec-at 25 "framedump off; status" --tick 27 --exit 2>&1) || fail "$3: the run exited non-zero"
    printf '%s\n' "$out" | grep -aq "Cube: $2 " || fail "$3: the hero is not in scene $2"
    for n in $(seq $FRAMES); do
        [ -s "$d/$n.png" ] && [ -s "$d/frames/0000$n.png" ] || fail "$3: no picture of frame $n"
        cmp -s "$d/$n.png" "$d/frames/0000$n.png" || failures="$failures
  $3: frame $n is not scene $2 in its own colours"
    done
}

failures=""
jump 97 42 "Zeelich to Citadel"
jump 42 97 "Citadel to Zeelich"
# Variable 253 is the chapter: the storm on Citadel is over from 2 on, and its palette with it.
jump 42 43 "the storm's end on Citadel" "vargame 253 2"
jump 42 43 "two neighbouring scenes"
[ -z "$failures" ] || fail "the screen has other colours than the scene:$failures"

pass "the first $FRAMES frames after a jump are in the new scene's colours, and an island's seam has no fade"
