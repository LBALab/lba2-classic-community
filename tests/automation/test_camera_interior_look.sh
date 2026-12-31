#!/usr/bin/env bash
# The right stick has the interior follow look toward a corner of the picture, and Enter gives the middle back.
#
# `cam_interior_look` is where the interior follow looks: 0 at the hero, in the middle, 1 to 4 toward a
# corner, with him on the other side of the picture. The trace has no column for it, but it has what it is made of: the pan (`panx`, `pany`) is
# the eye's distance from its tile (`lag*`) in pixels plus the place on the picture, so the second is the
# first less the last. Every place below is read that way, in pixels off the middle, right and down.
#
#   1  A PUSH PICKS, ONCE. Up and left looks to the top left; up and right to the top right, held for
#      longer than the glide there and still one pick; the opposite way, down and left, goes straight to
#      the bottom left; the same way again changes nothing, and so do straight sideways and a touch in
#      the dead zone. Enter gives the middle back. At 640x480 he stands 160 pixels to the other side and
#      96 up or 86 down.
#   2  BETWEEN THEM THE VIEW GLIDES, in 0.4 s: never more than LOOK_MAX_PX in a frame.
#   3  HE WALKS WITH THE CORNER: the place does not move by more than a rounded pixel while he crosses
#      the room, and where he walks is what it is without any of this, frame for frame.
#   4  A CAMERA SHOT IS THE DESIGNERS'. Walked into a zone at a corner, the view in the shot is the one
#      the middle's walk gets, to the pixel, and out of it he is back at the corner; both ways a glide of
#      the shot's own length, also after a push that changes nothing and with the stick held on the way out.
#   5  A CUTSCENE HAS THE MIDDLE, and a push during one picks nothing.
#   6  A ROOM AND A LOADED GAME OPEN ON THE CORNER, without sliding to it.
#   7  THE CORNER IS A SHARE OF THE PICTURE: at 1280x720 it is 320 and 144 pixels off.
#   8  NOTHING WITHOUT THE FOLLOW: with cam_interior 0, in the labyrinth, or with cam_stick_analog 0, a
#      push picks nothing, and the labyrinth's trace is the same with a corner chosen and without.
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: medium
TESTNAME=camera_interior_look
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

# The rooms of test_camera_interior_follow.sh: one with no camera zone, one walked into a zone and out,
# and one in the labyrinth mode.
ROOM=143
ZONE_ROOM=3
LABYRINTH=26
GLIDE_MAX_PX=12 # into a shot and out
LOOK_MAX_PX=36   # from one corner to another

# The trace is read from the engine's own log and the console's answers from what it prints, which in one
# capture would cut into each other.
LOG="$(user_dir)/adeline.log"
out="$(mktemp_ext .txt)"
got="$(mktemp_ext .tsv)"
ref="$(mktemp_ext .tsv)"
trap 'rm -f "$out" "$got" "$ref"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# arm <resolution> <cam_interior> <look> <first commands> [engine args...]: a run, traced, with every
# setting the arms differ in written each time, since they share the folder the settings are saved to.
arm() {
    local res="$1" on="$2" look="$3" execs="$4"
    shift 4
    rm -f "$LOG"
    ctl_headless --load "$CAM_SAVE" --fixed-dt 16 --resolution "$res" \
        --exec "cam_interior $on; cam_interior_look $look; cam_stick_analog 1; cam_shot_blend_ms 900; camtrace 1; $execs" \
        "$@" --exit >"$out" 2>/dev/null || fail "run '$execs' with the corner $look failed: exit $?"
}

# places <scale in tenths>: the last run's interior frames, a row each: its number from 1, the place on
# the picture, the view itself (tile and pan, in pixels), the blend's milliseconds left, the zone and
# the hero's position. The run's first interior frame is row 1, so tick T shows on row T + 1.
places() {
    cam_tsv "$LOG" | python3 -c '
import sys
s = int(sys.argv[1]) / 10.0
hdr, n = None, 0
for line in sys.stdin:
    f = line.rstrip("\n").split("\t")
    if hdr is None:
        hdr = f
        continue
    r = {k: int(v) for k, v in zip(hdr, f)}
    if r["ext"]:
        continue
    n += 1
    x = r["panx"] - s * (3 * (r["lagz"] - r["lagx"]) / 64)
    y = r["pany"] - s * ((15 * r["lagy"] - 6 * (r["lagx"] + r["lagz"])) / 256)
    vx = s * -24 * (r["tx"] - r["tz"]) + r["panx"]
    vy = s * (-12 * (r["tx"] + r["tz"]) + 15 * r["ty"]) + r["pany"]
    print("\t".join(str(v) for v in (n, round(x), round(y), round(vx), round(vy), r["ibl"], r["zone"], r["hxw"], r["hzw"])))
' "$1"
}

# at <rows> <row> <x> <y> <what>: his place there, to the pixel the pan rounds by.
at() {
    awk -F'\t' -v n="$2" -v x="$3" -v y="$4" '
        $1 == n { seen = 1; exit !($2 - x <= 1.5 && x - $2 <= 1.5 && $3 - y <= 1.5 && y - $3 <= 1.5) }
        END { if (!seen) exit 1 }' "$1" \
        || fail "$5: on frame $2 he is $(awk -F'\t' -v n="$2" '$1 == n { print $2 "," $3 }' "$1") off the middle, not $3,$4"
}
# steps <rows> <from> <to>: the largest move of the view in one frame between the two, and the sum.
steps() {
    awk -F'\t' -v a="$2" -v b="$3" '
        function d(v) { return v < 0 ? -v : v }
        $1 > a && $1 <= b { m = d($4 - px) + d($5 - py); sum += m; if (m > worst) worst = m }
        { px = $4; py = $5 }
        END { print worst + 0, sum + 0 }' "$1"
}
glides() { # glides <rows> <from> <to> <what> [most px in a frame]
    local worst sum most="${5:-$GLIDE_MAX_PX}"
    read -r worst sum <<<"$(steps "$1" "$2" "$3")"
    [ "$sum" -ge 100 ] || fail "$4: the view moved $sum px in all: there was nothing to glide over"
    [ "$worst" -le "$most" ] || fail "$4: the view moved $worst px in one frame, over $most"
}
# picked: the values cam_interior_look read or was set to in the run, in order.
picked() { grep -ao 'cam_interior_look = [0-9]' "$out" | awk '{ print $3 }' | paste -sd, -; }

# 1 to 3. The walk round the corners.
corners() { # corners <cam_interior>
    arm 640x480 "$1" 0 "cube $ROOM" \
        --exec-at 20 "stick -23000 -23000 5" --exec-at 110 "cam_interior_look; stick 23000 -23000 100" \
        --exec-at 220 "cam_interior_look; stick -23000 23000 5" \
        --exec-at 310 "cam_interior_look; stick -23000 23000 5" \
        --exec-at 400 "cam_interior_look; stick 32000 0 5" --exec-at 410 "stick 4000 -4000 5" \
        --exec-at 420 "cam_interior_look; input up 45" \
        --exec-at 500 "key enter 3" --exec-at 590 "cam_interior_look" --tick 595
}
corners 1
places 10 >"$got"
[ "$(wc -l <"$got")" -ge 590 ] || fail "only $(wc -l <"$got") interior frames traced"
[ "$(picked)" = 0,1,2,3,3,3,0 ] || fail "the pushes picked '$(picked)', want 0,1,2,3,3,3,0"
at "$got" 20 0 0 "before the first push"
at "$got" 48 160 86 "0.4 s after the push up and left"
at "$got" 110 160 86 "pushed up and left"
at "$got" 220 -160 86 "pushed up and right"
at "$got" 310 160 -96 "pushed the opposite way"
at "$got" 400 160 -96 "pushed the same way again"
at "$got" 420 160 -96 "pushed sideways and touched"
at "$got" 500 160 -96 "walked"
at "$got" 590 0 0 "after Enter"
for w in "20 110" "110 220" "220 310" "500 590"; do
    # shellcheck disable=SC2086  # the pair is the two arguments
    glides "$got" $w "the glide in frames $w" "$LOOK_MAX_PX"
done
off=$(awk -F'\t' '$1 > 400 && $1 <= 500 && ($2 < 158 || $2 > 162 || $3 < -98 || $3 > -94)' "$got" | wc -l)
[ "$off" -eq 0 ] || fail "walking at the corner he left his place on the picture on $off frames"
walked=$(awk -F'\t' '$1 > 420 && ($8 != x || $9 != z) { n++ } { x = $8; z = $9 } END { print n + 0 }' "$got")
[ "$walked" -gt 20 ] || fail "he walked on $walked frames only: nothing was held at the corner"

# 8. The same run without the follow: nothing picked, and he walked the same way.
corners 0
[ "$(picked)" = 0,0,0,0,0,0,0 ] || fail "with cam_interior 0 the pushes picked '$(picked)'"
places 10 >"$ref"
cmp -s <(cut -f1,8,9 "$got") <(cut -f1,8,9 "$ref") || fail "he walked another way with a corner held than without the follow"

# 4. Into a camera zone and out of it, looking to the top right and at him.
zone_walk() { # zone_walk <look> [engine args...]
    local look="$1"
    shift
    arm 640x480 1 "$look" "cube $ZONE_ROOM" --exec-at 20 "input down 110" --exec-at 170 "input up 50" "$@" --tick 330
}
zone_walk 0
places 10 >"$ref"
zone_walk 2
places 10 >"$got"
into=$(awk -F'\t' '$7 == 1 { print $1; exit }' "$got")
left=$(awk -F'\t' -v i="${into:-0}" 'i && $1 > i && $7 == 0 { print $1; exit }' "$got")
[ -n "$into" ] && [ -n "$left" ] && [ "$((left - into))" -gt 100 ] && [ "$left" -lt 230 ] \
    || fail "the walk in cube $ZONE_ROOM did not go into a zone and out (in on frame '$into', out on '$left')"
at "$got" "$((into - 1))" -160 86 "at the corner before the shot"
[ "$(sed -n "$((left - 1))p" "$got" | cut -f4,5)" = "$(sed -n "$((left - 1))p" "$ref" | cut -f4,5)" ] \
    || fail "in the shot the view is not the designers': $(sed -n "$((left - 1))p" "$got" | cut -f4,5) at the corner, $(sed -n "$((left - 1))p" "$ref" | cut -f4,5) in the middle"
at "$got" 325 -160 86 "at the corner again after the shot"
glides "$got" "$((into - 1))" "$((left - 1))" "the glide into the shot"
glides "$got" "$((left - 1))" 325 "the glide out of the shot"
# length <row>: how long the blend is that starts there, to a frame.
length() { awk -F'\t' -v n="$1" '$1 >= n && $1 <= n + 2 && $6 > most { most = $6 } END { print most + 0 }' "$got"; }
in_ms=$(length "$into") out_ms=$(length "$left")
[ "$in_ms" -ge 850 ] && [ "$out_ms" -ge 850 ] || fail "the glides into the shot and out take $in_ms and $out_ms ms, under the 900 of cam_shot_blend_ms"
# A push toward the corner it looks at already, and one held on the way out, are not the shot's.
zone_walk 2 --exec-at 5 "stick 23000 -23000 5" --exec-at "$((left - 30))" "stick 23000 23000 60"
places 10 >"$got"
[ "$(length "$into")" -eq "$in_ms" ] || fail "after a push that changed nothing the glide into the shot takes $(length "$into") ms, not $in_ms"
[ "$(length "$left")" -ge 850 ] || fail "with the stick held the glide out of the shot takes $(length "$left") ms"
at "$got" 325 -160 -96 "at the corner the stick was held toward on the way out"

# 5. A cutscene.
arm 640x480 1 3 "cube $ROOM" --exec-at 20 "cinema 1" --exec-at 110 "stick 23000 -23000 5" \
    --exec-at 130 "cam_interior_look; cinema 0" --tick 230
[ "$(picked)" = 3,3 ] || fail "a push during a cutscene picked '$(picked)'"
places 10 >"$got"
at "$got" 20 160 -96 "before the cutscene"
at "$got" 130 0 0 "in the cutscene"
at "$got" 229 160 -96 "after the cutscene"

# 6. Into the room, the game saved there, and loaded.
arm 640x480 1 4 "cube $ROOM" --exec-at 30 "savebug interior_look" --exec-at 50 "loadbug interior_look" --tick 90
[ "$(picked)" = 4 ] || fail "the corner read '$(picked)'"
places 10 >"$got"
[ "$(wc -l <"$got")" -ge 80 ] || fail "only $(wc -l <"$got") interior frames traced round the load"
for row in 1 2 50 53 "$(wc -l <"$got" | tr -d ' ')"; do at "$got" "$row" -160 -96 "round a load"; done
[ "$(steps "$got" 1 90)" = "0 0" ] || fail "the room slid to the corner: $(steps "$got" 1 90) px (worst frame, in all)"

# 7. In 16:9, at 720 lines. With no glide set, the corner is a cut: one frame to the next.
arm 1280x720 1 0 "cam_shot_blend_ms 0; cube $ROOM" --exec-at 10 "cam_interior_look 1" --tick 20
places 15 >"$got"
moved=$(awk -F'\t' '$1 == 10 { x = $4; y = $5 } $1 == 11 { print $4 - x "," $5 - y }' "$got")
[ "$moved" = "320,128" ] || fail "at 1280x720 looking to the top left puts him $moved from the middle, not 320,128"

# 8. With the stick left to its bindings, and in the labyrinth.
arm 640x480 1 0 "cam_stick_analog 0; cube $ROOM" --exec-at 20 "stick -23000 -23000 5" --exec-at 40 "cam_interior_look" --tick 45
[ "$(picked)" = 0,0 ] || fail "with cam_stick_analog 0 a push picked '$(picked)'"
labyrinth() {
    arm 640x480 1 "$1" "cube $LABYRINTH; input up 100" --exec-at 40 "stick 23000 -23000 5" --exec-at 100 "cam_interior_look" --tick 120
    [ "$(picked)" = "$1,$1" ] || fail "a push in the labyrinth picked '$(picked)'"
}
labyrinth 0
cam_tsv "$LOG" >"$ref"
labyrinth 3
cam_tsv "$LOG" >"$got"
[ "$(wc -l <"$got")" -gt 100 ] || fail "only $(wc -l <"$got") frames traced in the labyrinth"
cmp -s "$got" "$ref" || fail "the labyrinth's view is another with a corner chosen"

pass "four corners, the opposite one in one push, the middle by Enter, a glide between each; the walk, a shot, a cutscene, a load, 16:9 and the labyrinth"
