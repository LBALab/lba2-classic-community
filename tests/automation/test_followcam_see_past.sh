#!/usr/bin/env bash
# With cam_see_past on, the Auto camera stays level behind scenery, which turns see-through, and still tilts over a hill.
#
# cam_obstruct tilts the view over whatever stands between the camera and the hero. Scenery that
# hides him can be drawn see-through instead (SOURCES/NEARSCENERY.H), so with cam_see_past the
# search leaves scenery out. The ground cannot be seen through and still tilts the view.
#
# Test: the hero stands behind a house in the Citadel (scene 42) and under a slope in scene 105.
#   house, off       the view tilts over it: the place has something to see past
#   house, on        no tilt on any frame, and he is never drawn fully hidden
#   house, no fix    on with fix_near_scenery 0, where nothing is see-through: it tilts again
#   hill, on         it tilts as it does with the setting off
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise.
# Tier: medium
TESTNAME=followcam_see_past
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

run() { # tag settings scene teleport
    mkdir "$work/$1.user"
    LBA2_USER_DIR="$work/$1.user" ctl_headless --load "$CAM_SAVE" --fixed-dt 16 \
        --exec "skipmodals 1; godmode 1; cam_follow 1; cam_hold_angle 1; $CAM_PLAIN; cam_obstruct 1; $2; camtrace 1" \
        --exec-at 20 "cube $3" --exec-at 45 "teleport $4" --tick 260 --exit > "$work/$1.log" 2>&1
}

HOUSE=(42 "14328 1200 7933 174")
HILL=(105 "25537 770 4174 683")
run house-off "cam_see_past 0" "${HOUSE[@]}" &
run house-on "cam_see_past 1" "${HOUSE[@]}" &
run house-nofix "cam_see_past 1; fix_near_scenery 0" "${HOUSE[@]}" &
run hill-off "cam_see_past 0" "${HILL[@]}" &
run hill-on "cam_see_past 1" "${HILL[@]}" &
wait

# <tag>: over the frames after he has landed, "frames, most extra tilt, frames drawn hidden"
seen() {
    cam_tsv "$work/$1.log" | awk '
        NR == 1 { for (i = 1; i <= NF; i++) col[$i] = i; next }
        { n++; o[n] = $col["obs"]; h[n] = $col["hid"] }
        END { for (i = n - 120; i <= n; i++) if (i > 0) { k++; if (o[i] > most) most = o[i]; if (h[i] > 0) hid++ }
              print k + 0, most + 0, hid + 0 }'
}

read -r n off _ <<< "$(seen house-off)"
[ "$n" -gt 100 ] || fail "the camera was traced on $n frames: $(tail -3 "$work/house-off.log")"
[ "$off" -ge 200 ] || fail "with cam_see_past 0 the house tilts the view by $off: nothing here to see past"
read -r _ on hidden <<< "$(seen house-on)"
[ "$on" -eq 0 ] || fail "with cam_see_past 1 the house still tilts the view by $on"
[ "$hidden" -eq 0 ] || fail "with cam_see_past 1 he is drawn hidden behind the house on $hidden frames"
read -r _ nofix _ <<< "$(seen house-nofix)"
[ "$nofix" -ge 200 ] || fail "with fix_near_scenery 0 nothing is see-through, and the house tilts the view by only $nofix"
read -r _ hilloff _ <<< "$(seen hill-off)"
read -r _ hillon _ <<< "$(seen hill-on)"
[ "$hilloff" -ge 200 ] && [ "$hillon" -ge 200 ] \
    || fail "the slope tilts the view by $hillon with cam_see_past 1 and $hilloff with it off"
pass "a house that tilted the view by $off leaves it level, by $nofix again without the see-through; a slope tilts it by $hillon ($hilloff with the setting off)"
