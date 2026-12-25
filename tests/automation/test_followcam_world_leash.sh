#!/usr/bin/env bash
# cam_world_leash: the Auto camera turns toward where Twinsen is heading, as though he pulled it
# along on a leash, instead of coming back behind him.
#
#   - Running across the view turns the camera toward his path, from either side and never past it,
#     by the ground he covers: sooner the higher the value, the same at 16 and 32 ms an update.
#   - Running straight away from the camera or straight at it turns nothing.
#   - Turning on the spot, standing and backing up turn nothing.
#   - After an orbit it waits out the grace, then goes on from where the player left the camera.
#
# The contrast is cam_world_return, which the setting replaces: over the same run straight at the
# camera it brings the camera all the way round.
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: medium
TESTNAME=followcam_world_leash
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

# Asked through varlist rather than by naming the setting: a bare name of a number says nothing on a
# binary without it.
case "$(ctl_headless --exec 'varlist' --tick 2 --exit 2>/dev/null)" in
    *cam_world_leash*) ;;
    *) skip "binary has no cam_world_leash setting" ;;
esac

work="$(mktemp -d -t lba2-followcam-world-leash-XXXXXX)"
trap 'rm -rf "$work"' EXIT

# Cube 48, a stretch of flat sand he can run along for four seconds with heading 1536.
SPOT="6017 2600 9983"
AHEAD=1536

# run <name> <ms an update> <facing the camera settles behind> <cvars> [engine args...]
# He is turned to face AHEAD with the anchor on, so the pan is exactly the turn and starts no grace.
run() {
    local name="$1" ms="$2" from="$3" cvars="$4"
    shift 4
    # A settings folder per run, so no run boots with the last one's settings.
    LBA2_USER_DIR="$work/user-$name"
    export LBA2_USER_DIR
    mkdir -p "$LBA2_USER_DIR"
    ctl_headless --load "$CAM_SAVE" --fixed-dt "$ms" --fixed-timestep "$ms" \
        --exec "cube 48; cam_follow 1; $CAM_PLAIN; cam_hold_angle 0; $cvars; godmode 1" \
        --exec-at 20 "teleport $SPOT $from" \
        --exec-at 200 "camtrace 1; cam_world_anchor 1" \
        --exec-at 205 "teleport $SPOT $AHEAD" "$@" --exit > "$work/$name.log" 2>&1 \
        || fail "run $name failed: exit $?"
    # From the log file: the capture holds the console's echo too, and the two collide.
    cam_tsv "$LBA2_USER_DIR/adeline.log" > "$work/$name.tsv"
}

# pans <name> <from> <to> -- how far the camera's target is from straight behind him, signed, on
# each of those traced frames, with whether he moved.
pans() {
    awk -v from="$2" -v to="$3" '
        NR == 1 { for (i = 1; i <= NF; i++) col[$i] = i; next }
        NR - 1 >= from && NR - 1 <= to { d = $col["add"]; if (d > 2048) d -= 4096; print d, $col["moving"] }' \
        "$work/$1.tsv"
}
pan_at() { pans "$1" "$2" "$2" | cut -d' ' -f1; }
moved_in() { pans "$@" | grep -c ' 1$'; }

# --- Across the view ----------------------------------------------------------------------------
# Rows count from the frame the trace is switched on. He starts at row 15 and runs for 3.2 seconds.
across() { # <name> <ms an update> <facing the camera settles behind> <leash>
    local name="$1" last=$(( 15 + 3200 / $2 )) start back want got off
    run "$name" "$2" "$3" "cam_world_leash $4" --exec-at 215 "input up $(( 3200 / $2 ))" --tick $(( 202 + last ))

    start="$(pan_at "$name" 10)"
    [ "${start#-}" -eq 1024 ] || fail "$name starts from a pan of $start units, not a quarter turn"
    [ "$(moved_in "$name" 15 "$last")" -ge $(( (last - 15) * 9 / 10 )) ] \
        || fail "$name: he ran only $(moved_in "$name" 15 "$last") of $(( last - 15 )) frames"

    # Never away from his path, and never past it.
    back="$(pans "$name" 10 "$last" | awk '
        { d = ($1 < 0) ? -$1 : $1; if (NR == 1) neg = ($1 < 0); else if (d > was || ($1 != 0 && ($1 < 0) != neg)) n++; was = d }
        END { print n + 0 }')"
    [ "$back" -eq 0 ] || fail "$name: on $back frames the camera turned away from his path or past it"

    # As far as the ground he covered says and no more: along a straight path tan(pan / 2) falls by
    # a factor e for each length of the leash, which is the camera's distance over the percentage.
    # Measured on his own place, since an update twice as long does not carry him quite as far.
    want="$(awk -v last="$last" -v leash="$4" '
        NR == 1 { for (i = 1; i <= NF; i++) col[$i] = i; next }
        NR - 1 == 10 { x = $col["hxw"]; z = $col["hzw"] }
        NR - 1 == last {
            x = $col["hxw"] - x; z = $col["hzw"] - z
            t = exp(-sqrt(x * x + z * z) * leash / 100 / $col["dist"])
            printf "%d", 2 * atan2(t, 1) * 4096 / 6.2831853 + 0.5 }' "$work/$name.tsv")"
    got="$(pan_at "$name" "$last")"
    off=$(( ${got#-} - want ))
    [ "${off#-}" -le 4 ] || fail "$name: the camera is $got units off his path where a leash of $4 leaves $want"
    came="$came${came:+, }$got ($name)"
}
came=""
across right 16 512 300
across left 16 2560 300
across long-update 32 512 300
across slow 16 512 100
across fast 16 512 500

# --- Along the view -----------------------------------------------------------------------------
run away 16 "$AHEAD" "cam_world_leash 300" --exec-at 215 "input up 200" --tick 417
run toward 16 $(( AHEAD + 2048 )) "cam_world_leash 300" --exec-at 215 "input up 200" --tick 417
run return 16 $(( AHEAD + 2048 )) "cam_world_leash 0" --exec-at 215 "input up 200" --tick 417
for name in away toward return; do
    [ "$(moved_in $name 15 215)" -ge 180 ] || fail "$name: he ran only $(moved_in $name 15 215) frames"
done
widest() { pans "$@" | awk -v at="$4" '{ d = $1 - at; if (d > 2048) d -= 4096; if (d < -2048) d += 4096; if (d < 0) d = -d; if (d > w) w = d } END { print w + 0 }'; }
[ "$(widest away 10 215 0)" -le 2 ] || fail "running straight away from the camera turned it by $(widest away 10 215 0) units"
[ "$(widest toward 10 215 2048)" -le 20 ] \
    || fail "running straight at the camera turned it by $(widest toward 10 215 2048) units"
back="$(pan_at return 215)"
[ "${back#-}" -le 100 ] \
    || fail "with cam_world_leash 0 the run at the camera left it $back units from behind him: the contrast is gone"

# --- An orbit, a turn on the spot, a stand and a step back ----------------------------------------
# The grace is 60 frames of running (cam_recenter_delay).
run hands 16 "$AHEAD" "cam_world_leash 300" \
    --exec-at 210 "camnudge 40 0 20" \
    --exec-at 240 "input up 160" \
    --exec-at 410 "input left 40" \
    --exec-at 480 "input down 60" \
    --tick 560
orbit="$(pan_at hands 39)"
[ "${orbit#-}" -ge 600 ] || fail "the orbit left a pan of only $orbit units"
[ "$(widest hands 39 95 "$orbit")" -eq 0 ] || fail "the camera started back $(widest hands 39 95 "$orbit") units before the grace after the orbit was over"
after="$(pan_at hands 200)"
[ "${after#-}" -le $(( ${orbit#-} - 200 )) ] || fail "after the grace the camera turned only from $orbit to $after units"
jump="$(pans hands 95 200 | awk 'NR > 1 { d = $1 - p; if (d < 0) d = -d; if (d > m) m = d } { p = $1 } END { print m + 0 }')"
[ "$jump" -le 10 ] || fail "after the grace the camera jumped by $jump units in one frame instead of starting from the angle it was left at"

# His turn is taken out of the pan, so it is the target that has to hold.
target() { awk -v from="$1" -v to="$2" 'NR == 1 { for (i = 1; i <= NF; i++) col[$i] = i; next } NR - 1 >= from && NR - 1 <= to { print $col["target"], $col["heroBeta"] }' "$work/hands.tsv"; }
[ "$(target 208 280 | cut -d' ' -f2 | sort -u | wc -l)" -ge 20 ] || fail "he never turned on the spot"
[ "$(moved_in hands 285 340)" -ge 20 ] || fail "he never backed up"
held="$(target 208 358 | cut -d' ' -f1 | sort -u | wc -l | tr -d ' ')"
[ "$held" -eq 1 ] || fail "the target took $held values while he turned on the spot, stood and backed up"

pass "after a run across the view a quarter turn is down to $came, as the geometry has it; straight at the camera it held (the return ended at $back); after an orbit of $orbit it waited out the grace and went on to $after, and it held through a turn, a stand and a step back"
