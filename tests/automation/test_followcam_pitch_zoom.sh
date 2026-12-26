#!/usr/bin/env bash
# With cam_pitch_zoom on, the Auto camera moves in as it is tilted down to the ground and back out to the player's zoom as it is raised.
#
# The distance is decided by the pitch and the zoom alone, so every way of getting to a pitch has to
# end at the same distance: the keys, the mouse, the stick, a slow nudge and a fast one, with
# updates of 8, 16 and 33 ms. It gets there without a jump, the setting switched on or off over a
# standing hero included, but Center camera, a cut, starts where it belongs.
#
# The pitch that counts is the camera's own. The shot of cube 90's zone 21 is flatter than the player
# can tilt, and it is lent: the arm stays as it is under it and on the way back.
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: big
TESTNAME=followcam_pitch_zoom
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

# Asked through varlist rather than by naming the setting: a bare name toggles a boolean cvar.
case "$(ctl_headless --exec 'varlist cam_' --tick 2 --exit 2>/dev/null)" in
    *cam_pitch_zoom*) ;;
    *) skip "binary has no cam_pitch_zoom setting" ;;
esac

work="$(mktemp -d -t lba2-followcam-pitch-zoom-XXXXXX)"
trap 'rm -rf "$work"' EXIT

REST=13750      # FOLLOW_CAM_INITIAL_DIST, the zoom every session starts at
K_NUMPAD_MUL=85 # zoom out

# The runs start on their own, each in its own folder: a console setting persists to lba2.cfg.
# run <name> <first cvars> <engine args...>: every other camera behaviour is off, unless the
# cvars turn it on again.
run() {
    local name="$1" cvars="$2"
    shift 2
    mkdir -p "$work/user-$name"
    LBA2_USER_DIR="$work/user-$name" ctl_headless --load "$CAM_SAVE" --fixed-dt 16 \
        --exec "cam_follow 1; $CAM_PLAIN; cam_hold_angle 1; camtrace 1; $cvars" \
        "$@" --exit > "$work/$name.log" 2>&1 || fail "run $name failed: exit $?"
    cam_tsv "$work/$name.log" > "$work/$name.tsv"
    [ "$(wc -l < "$work/$name.tsv")" -gt 40 ] || fail "$name: no camera trace"
}

# at <name> <row> <column>: one value; row -1 is the last.
at() {
    awk -v row="$2" -v want="$3" '
        NR == 1 { for (i = 1; i <= NF; i++) if ($i == want) col = i; next }
        { v = $col } NR == row + 2 { found = 1; exit } END { if (row < 0 || found) print v }' "$work/$1.tsv"
}

# jump <name> <from row> <to row>: the most the distance moved from one row to the next.
jump() {
    awk -v from="$2" -v to="$3" '
        NR == 1 { for (i = 1; i <= NF; i++) if ($i == "dist") col = i; next }
        { d = $col - prev; if (d < 0) d = -d; if (NR - 2 > from && NR - 2 <= to && d > most) most = d; prev = $col }
        END { print most + 0 }' "$work/$1.tsv"
}

# range <name> <from row> <to row>: the shortest and the longest distance over those rows.
range() {
    awk -v from="$2" -v to="$3" '
        NR == 1 { for (i = 1; i <= NF; i++) if ($i == "dist") col = i; next }
        NR - 2 >= from && NR - 2 <= to { if (lo == "" || $col < lo) lo = $col; if ($col > hi) hi = $col }
        END { print lo, hi }' "$work/$1.tsv"
}

# --- Off, the pitch does not move the camera in ------------------------------------------------
SWEEP=(--exec-at 20 "camnudge 0 -5 60" --exec-at 120 "camnudge 0 5 60" --tick 220)
run off "" "${SWEEP[@]}"
[ "$(at off 100 alpha)" = 150 ] || fail "the camera was not tilted down to 150 but to $(at off 100 alpha): nothing to measure"
[ "$(range off 0 9999)" = "$REST $REST" ] || fail "with the setting off the distance ran over $(range off 0 9999), not $REST"

# --- On, down and back up ------------------------------------------------------------------------
run on "cam_pitch_zoom 1" "${SWEEP[@]}"
near="$(at on 115 dist)"
[ "$near" -lt $((REST * 9 / 10)) ] || fail "tilted down to the ground the camera is at $near of $REST: not in closer"
[ "$(at on -1 dist)" = "$REST" ] || fail "raised again the camera is at $(at on -1 dist), not back at $REST"
[ "$(range on 0 9999)" = "$near $REST" ] || fail "on the way down and up the distance ran over $(range on 0 9999), not $near to $REST"
most="$(jump on 1 9999)"
[ "$most" -le 300 ] || fail "tilting moved the camera by $most in one step: a jump"

# --- The same pitch is the same distance -----------------------------------------------------------
# To the lowest pitch and to a middle one, 235, by devices, speeds and frame lengths. With the
# fixed step on an update is 16 ms long at any frame length, without it as long as the frame.
# Scancode 86 is the numpad's minus, one of the tilt keys; the save starts at 315.
while IFS='|' read -r name dt extra pitch cmd; do
    # shellcheck disable=SC2086 # the extra arguments split on spaces on purpose
    run "$name" "cam_pitch_zoom 1" --fixed-dt "$dt" $extra --exec-at 20 "$cmd" --tick 200
    alpha="$(at "$name" -1 alpha)"
    [ "$alpha" = "$pitch" ] || fail "$name: the pitch came to $alpha, not $pitch: nothing to compare"
    dist="$(at "$name" -1 dist)"
    if [ "$pitch" = 150 ]; then
        [ "$dist" = "$near" ] || fail "$name: at the lowest pitch the camera is at $dist, not $near"
    else
        mid="${mid:-$dist}"
        [ "$dist" = "$mid" ] || fail "$name: at pitch $pitch the camera is at $dist, not $mid"
    fi
done <<'RUNS'
low_fast|16||150|camnudge 0 -40 20
low_key|16||150|key 86 60
low_mouse|16||150|mouse 0 -20 60 2
low_stick|16||150|stick 0 -32000 120
low_33|33|--fixed-timestep 0|150|camnudge 0 -5 60
mid_slow|16||235|camnudge 0 -1 80
mid_fast|16||235|camnudge 0 -80 1
mid_step|33||235|camnudge 0 -8 10
mid_8|8|--fixed-timestep 0|235|camnudge 0 -8 10
mid_33|33|--fixed-timestep 0|235|camnudge 0 -8 10
RUNS
if [ "$mid" -le "$near" ] || [ "$mid" -ge "$REST" ]; then fail "at pitch 235 the camera is at $mid, not between $near and $REST"; fi

# --- Switched on and off over a standing hero ---------------------------------------------------------
run switch "" --exec-at 10 "camnudge 0 -40 20" --exec-at 100 "cam_pitch_zoom 1" --exec-at 160 "cam_pitch_zoom 0" --tick 230
[ "$(at switch 98 dist)" = "$REST" ] || fail "before the setting was switched on the camera was at $(at switch 98 dist)"
[ "$(at switch 158 dist)" = "$near" ] || fail "switched on over a standing hero the camera came to $(at switch 158 dist), not $near"
[ "$(at switch -1 dist)" = "$REST" ] || fail "switched off over a standing hero the camera came to $(at switch -1 dist), not back to $REST"
most="$(jump switch 1 9999)"
[ "$most" -le $(((REST - near) / 4)) ] || fail "switching moved the camera by $most in one step: a jump"

# --- The player's own zoom -----------------------------------------------------------------------------
# Zoomed out the camera is further off at the lowest pitch too, and the zoom is there again raised.
run zoomed "cam_pitch_zoom 1" --exec-at 10 "key $K_NUMPAD_MUL 20" --exec-at 80 "camnudge 0 -40 20" --exec-at 160 "camnudge 0 40 10" --tick 230
far="$(at zoomed 78 dist)"
[ "$far" -gt "$REST" ] || fail "the zoom-out key left the camera at $far: nothing to compare"
[ "$(at zoomed 158 dist)" -gt "$near" ] || fail "at the lowest pitch a longer zoom made no difference: $(at zoomed 158 dist)"
[ "$(at zoomed -1 dist)" = "$far" ] || fail "raised, the camera is at $(at zoomed -1 dist), not at the player's zoom, $far"

# --- Center camera ---------------------------------------------------------------------------------------
# A cut to the resting pitch: the first frame of the new view is at its distance.
for how in "key enter 2" "mouse 0 0 1 4"; do
    run cut "cam_pitch_zoom 1" --exec-at 10 "camnudge 0 -40 20" --exec-at 100 "$how" --tick 160
    cut="$(awk 'NR == 1 { for (i = 1; i <= NF; i++) { if ($i == "alpha") a = i; if ($i == "dist") d = i }; next }
        NR > 60 && $a != 150 { print $d; exit }' "$work/cut.tsv")"
    [ "$cut" = "$REST" ] || fail "$how: Center camera's first view is at ${cut:-no new pitch}, not $REST"
done

# --- A scripted shot ----------------------------------------------------------------------------------------
# Into the box of a shot that fires once, and out again (test_camzone_return.sh has the places).
run shot "cam_pitch_zoom 1; cam_zone_return 1; cube 90" \
    --exec-at 20 "teleport 18000 3900 8000" --exec-at 90 "camnudge 0 5 2" \
    --exec-at 120 "teleport 19000 3900 4600" --exec-at 200 "teleport 18000 3900 8000" --tick 330
[ "$(at shot 190 inshot)" = 1 ] || fail "the shot never fired"
[ "$(at shot 190 alpha)" -lt 150 ] || fail "the shot's pitch is $(at shot 190 alpha): not a flat one"
[ "$(at shot -1 loan)" = 0 ] || fail "the shot's pitch was not given back by the end of the run"
[ "$(range shot 121 9999)" = "$REST $REST" ] || fail "a flat shot's pitch moved the camera in: the distance ran over $(range shot 121 9999)"

pass "$REST from the resting pitch up, $mid at 235 and $near at the lowest, by every way there; no jump switched on or off, a cut on Center camera, a lent pitch left alone"
