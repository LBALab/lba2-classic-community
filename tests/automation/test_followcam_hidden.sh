#!/usr/bin/env bash
# With cam_obstruct on, a hero hidden under a roof or a deck does not send the Auto camera up to a top-down view, nor cut it round: it comes back down, and eases round behind him if he stays hidden.
#
# The clearance raises the view a step for each frame the hero is drawn hidden with the search
# silent. Three places try it where that does not help:
#
#   - Cube 97, in the ferryman's pagoda, whose roof is over the hero's head. He is in plain view
#     from the side all the way round. A search that looks down over the roof lifts the view into
#     it and hides him. The same turn with the player's tilt set steep is the control: the roof
#     does hide him from there, and the view has to come down, not go up.
#   - Cube 42 near the seam with cube 43, walking under a deck with the camera at his side. He
#     comes out again by himself, so the pan the player set stays.
#   - The same deck, standing still with the camera turned to where the deck hides him. Nothing
#     the pitch can do shows him, so the camera turns round behind him.
#
# What is asserted in each is the shape of the motion: how steep the view gets, and how far it
# moves from one frame to the next. A recentre is one frame of 60 degrees of pitch.
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: medium
TESTNAME=followcam_hidden
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

round="$(mktemp)"; tilted="$(mktemp)"; slow="$(mktemp)"; walk="$(mktemp)"; stand="$(mktemp)"
trap 'rm -f "$round" "$tilted" "$slow" "$walk" "$stand"' EXIT

# Angles are 4096 to the turn: 1024 is straight down, and 80 is seven degrees.
STEEP=800
JUMP=80

# shape <log> <from frame> -- over the frames from there on, one line of:
#   hidden    frames on which he was drawn fully hidden
#   sent      frames on which the camera was sent back behind him
#   top       the steepest pitch shown
#   dpitch    the largest change of the pitch shown from one frame to the next
#   dyaw      the same for the yaw
#   least     the smallest extra (below 0 where the player's tilt is taken back)
#   pan0 pan1 the pan at the start and at the end, 0..4095
#   last      1 if he is hidden at the end
shape() {
    cam_tsv "$1" | awk -v from="$2" '
        NR == 1 { for (i = 1; i <= NF; i++) col[$i] = i; next }
        NR - 1 < from || $col["ext"] != 1 { next }
        {
            p = $col["salpha"]; y = $col["sbeta"]
            if (n++) {
                d = p - lastp; if (d < 0) d = -d; if (d > dp) dp = d
                d = y - lasty; if (d < 0) d = -d; if (d > 2048) d = 4096 - d; if (d > dy) dy = d
            } else {
                pan0 = $col["add"]
            }
            lastp = p; lasty = y
            if (p > top) top = p
            if ($col["hid"] > 0) hidden++
            if ($col["hid"] == 3) sent++
            if ($col["obs"] < least) least = $col["obs"]
            pan1 = $col["add"]; last = ($col["hid"] > 0)
        }
        END { print hidden + 0, sent + 0, top + 0, dp + 0, dy + 0, least + 0, pan0 + 0, pan1 + 0, last + 0 }'
}

# Once round him in the pagoda, 8 units a frame.
cam_run "$round" "$CAM_PLAIN; cam_obstruct 1" \
    --exec-at 61 "camnudge 8 0 512" --tick 640

# The same with the view tilted 320 units steeper first.
cam_run "$tilted" "$CAM_PLAIN; cam_obstruct 1" \
    --exec-at 40 "camnudge 0 8 40" --exec-at 100 "camnudge 8 0 512" --tick 700

# And at 30 frames a second, where the view is updated twice for each picture.
cam_run "$slow" "$CAM_PLAIN; cam_obstruct 1" --fixed-dt 33 \
    --exec-at 40 "camnudge 0 8 40" --exec-at 100 "camnudge 8 0 512" --tick 400

# Under the deck by the seam, the camera at his side as the teleport leaves it.
cam_run "$walk" "$CAM_PLAIN; cam_obstruct 1; cam_zone_skip 1; cam_world_anchor 1" \
    --exec-at 20 "cube 42" \
    --exec-at 60 "teleport 5000 250 19200 3072" \
    --exec-at 70 "input up 170" --tick 260

# Standing under it, the camera behind him and then turned.
cam_run "$stand" "$CAM_PLAIN; cam_obstruct 1; cam_zone_skip 1" \
    --exec-at 20 "cube 42" \
    --exec-at 50 "teleport 1200 250 19200 1024" \
    --exec-at 52 "key enter 3" \
    --exec-at 110 "camnudge 30 0 34" --tick 420

read -r r_hidden r_sent r_top _ <<< "$(shape "$round" 60)"
read -r t_hidden t_sent t_top t_dp t_dy t_least _ _ t_last <<< "$(shape "$tilted" 90)"
read -r l_hidden l_sent l_top l_dp _ <<< "$(shape "$slow" 90)"
read -r w_hidden w_sent w_top w_dp w_dy _ w_pan0 w_pan1 w_last <<< "$(shape "$walk" 70)"
read -r s_hidden s_sent s_top s_dp s_dy _ _ s_pan1 s_last <<< "$(shape "$stand" 105)"

[ "$r_hidden" -eq 0 ] && [ "$r_sent" -eq 0 ] && [ "$r_top" -lt 500 ] \
    || fail "with the camera going round the hero in the pagoda he was hidden on $r_hidden frame(s) and the camera sent back behind him $r_sent time(s), the pitch reaching $r_top"

[ "$t_hidden" -ge 1 ] \
    || fail "with the view tilted steep the pagoda's roof never hid the hero: the turn at the preset tilt says nothing about a roof"
[ "$t_top" -lt "$STEEP" ] && [ "$t_least" -lt 0 ] && [ "$t_sent" -eq 0 ] && [ "$t_last" -eq 0 ] \
    || fail "hidden under the roof with the view tilted steep, the pitch reached $t_top, was taken back by $t_least, the camera was sent behind him $t_sent time(s), and he was hidden at the end: $t_last"
[ "$t_dp" -lt "$JUMP" ] && [ "$t_dy" -lt "$JUMP" ] \
    || fail "under the roof the view moved $t_dp in pitch and $t_dy in yaw in one frame"

[ "$l_hidden" -ge 1 ] && [ "$l_top" -lt "$STEEP" ] && [ "$l_sent" -eq 0 ] && [ "$l_dp" -lt "$JUMP" ] \
    || fail "at 30 frames a second he was hidden under the roof on $l_hidden frame(s), the pitch reached $l_top, moved $l_dp in one frame, and the camera was sent behind him $l_sent time(s)"

[ "$w_hidden" -ge 1 ] \
    || fail "the walk under the deck never hid the hero: nothing to answer"
[ "$w_top" -lt "$STEEP" ] && [ "$w_dp" -lt "$JUMP" ] && [ "$w_dy" -lt "$JUMP" ] \
    || fail "on the walk under the deck the pitch reached $w_top, and the view moved $w_dp in pitch and $w_dy in yaw in one frame"
[ "$w_sent" -eq 0 ] && [ "$w_pan1" = "$w_pan0" ] && [ "$w_last" -eq 0 ] \
    || fail "on the walk under the deck the camera was sent behind the hero $w_sent time(s), the pan went from $w_pan0 to $w_pan1, and he was hidden at the end: $w_last"

[ "$s_hidden" -ge 1 ] && [ "$s_sent" -ge 1 ] \
    || fail "standing under the deck the hero was hidden on $s_hidden frame(s) and the camera sent behind him $s_sent time(s): no turn to measure"
[ "$s_top" -lt "$STEEP" ] && [ "$s_dp" -lt "$JUMP" ] && [ "$s_dy" -lt "$JUMP" ] \
    || fail "standing under the deck the pitch reached $s_top, and the view moved $s_dp in pitch and $s_dy in yaw in one frame"
[ "$s_pan1" -eq 0 ] && [ "$s_last" -eq 0 ] \
    || fail "standing under the deck the pan ended at $s_pan1, and he was hidden at the end: $s_last"

pass "round him in the pagoda he was never hidden, the pitch at most $r_top; tilted steep he was hidden on $t_hidden frame(s) and the tilt taken back by $((-t_least)); walking under the deck he was hidden on $w_hidden, the pitch at most $w_top and the pan kept; standing there he was hidden on $s_hidden and the camera turned behind him, at most $s_dp in pitch and $s_dy in yaw a frame"
