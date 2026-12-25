#!/usr/bin/env bash
# With cam_obstruct on, the Auto camera looks over a building the hero goes behind, and not over a street lamp that leaves him in plain sight.
#
# The search that says how steeply to look down tests the boxes round the scenery, and the box
# round a street lamp is 826 units square with a pole of 200 in it. The Auto camera asks it on
# every update, so taking its answer for a lamp would swing the view up to 73 degrees and back
# down again as the hero runs past. What counts is how much of him the lamp itself covers.
#
# Both places are in Francos' village (cube 109). At the first a lamp stands between the camera
# and the hero: standing there and running off, the view should stay at the player's own pitch
# with the hero in sight. That the lamp's box is in the way is shown by the classic camera, whose
# Center camera asks the same search once and does look over it.
#
# At the second he runs in behind a house, and there the view should go up. It is what keeps a
# rule that leaves out all scenery from passing. The edge of the roof passes in front of him as the
# view rises over it, which takes a frame. How a building that would hide him for good is looked
# over is followcam_obstruct's subject.
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: medium
TESTNAME=followcam_thin
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

work="$(mktemp -d -t lba2-followcam-thin-XXXXXX)"
trap 'rm -rf "$work"' EXIT

# place <name> <settings> <x> <y> <z> <facing> <steps he runs for>: Center camera (0x200), a
# stand, and a run straight on
place() {
    cam_run "$work/$1.log" "cam_hold_angle 0; $CAM_PLAIN; cam_zone_skip 1; $2; behaviour 1" \
        --exec-at 20 "cube 109" \
        --exec-at 40 "teleport $3 $4 $5 $6" \
        --exec-at 60 "input 0x200 2" \
        --exec-at 160 "input up $7" --tick $((160 + $7))
}

# seen <name>: "<largest extra pitch> <frames hidden> <steepest own pitch> <how far he ran>", from
# after the camera has come round behind him
seen() {
    cam_tsv "$work/$1.log" | awk '
        NR == 1 { for (i = 1; i <= NF; i++) col[$i] = i; next }
        NR > 100 {
            if ($col["obs"] > extra) extra = $col["obs"]
            if ($col["hid"] != 0) hidden++
            if ($col["alpha"] > steep) steep = $col["alpha"]
            x = $col["hxw"]; z = $col["hzw"]
            if (!n++) { x0 = x; z0 = z }
        }
        END { print extra + 0, hidden + 0, steep + 0, int(sqrt((x - x0) ^ 2 + (z - z0) ^ 2)) }'
}

lamp=(18159 1526 4306 1776 60)
house=(17710 960 22264 963 60)
place lamp "cam_obstruct 1" "${lamp[@]}"
place classic "cam_follow 0" "${lamp[@]}"
place house "cam_obstruct 1" "${house[@]}"

read -r _ _ steep _ <<< "$(seen classic)"
[ "$steep" -ge 600 ] \
    || fail "the classic camera's pitch beside the lamp is $steep: the lamp's box is not in the way there, and nothing is shown"
read -r extra hidden _ ran <<< "$(seen lamp)"
[ "$ran" -ge 500 ] || fail "he only ran $ran units past the lamp"
[ "$extra" -eq 0 ] && [ "$hidden" -eq 0 ] \
    || fail "beside the lamp the view was tilted up by $extra, with the hero hidden on $hidden frame(s)"

read -r raised behind _ _ <<< "$(seen house)"
[ "$raised" -ge 100 ] && [ "$behind" -le 2 ] \
    || fail "at the house the view was raised by $raised, with the hero hidden on $behind frame(s)"

pass "no tilt beside a lamp whose box the classic camera looks over at $steep, standing and over $ran units run; up to $raised over the house he goes behind, with him hidden on $behind frame(s)"
