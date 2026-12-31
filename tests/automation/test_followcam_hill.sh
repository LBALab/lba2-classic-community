#!/usr/bin/env bash
# With cam_ground on, the Auto camera tilts up before a hill beside it fills the picture with black or hides the hero.
#
# The exterior draws no polygon with a corner nearer than 3000 units to the eye, so a hill the
# camera swings into is a hole in the picture, black where there is nothing behind it. It comes
# before the hill hides the hero, and not only when it does.
#
# Two turns on the spot, each into a run, bring the camera round into one: a low hill on the
# Emerald Moon (cube 75) and a rock higher than the camera on the Mosquibees' island (cube 105).
# With the setting on, the Moon's picture should stay whole, the rock's mostly, and the hero
# should be in view on every frame of both. With it off the same walks have to show the black, or
# the route has missed the hill. The setting works on the frame alone: the camera's own state is
# the same on every row with it on or off. And in the open there should be nothing of it.
#
# fix_near_scenery is off: with it a hill close by is drawn and not black, and the tilt is the same.
#
# Local-only (needs retail data). Not in host_quick CI.
# Tier: medium
TESTNAME=followcam_hill
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

work="$(mktemp -d -t lba2-followcam-hill-XXXXXX)"
trap 'rm -rf "$work"' EXIT

# walk <name> <settings> <cube> <x> <y> <z> <facing> <turn> <its length> <step...>: Center
# camera (0x200), turn on the spot, then run, taking a picture at each of the steps. From a new
# game, whose story leaves him alone in these scenes; no scripted shot takes the view from him.
walk() {
    local name="$1" set="$2" cube="$3" at="$4 $5 $6 $7" turn="$8" turned="$9" step
    local shots=()
    shift 9
    for step in "$@"; do
        shots+=(--exec-at "$step" "screenshot $(engine_path "$work/$name-$step.png")")
    done
    ctl_headless --fixed-dt 16 --exec "skipmodals 1" \
        --exec-at 300 "cam_follow 1; cam_hold_angle 0; $CAM_PLAIN; cam_zone_skip 1; cam_world_anchor 1; cam_ease_ms 300; cam_target_ms 300; fix_near_scenery 0; $set; cube $cube" \
        --exec-at 320 "teleport $at; behaviour 1" \
        --exec-at 340 "input 0x200 2; camtrace 1" \
        --exec-at 360 "input $turn $turned" \
        --exec-at 420 "input up 100" "${shots[@]}" --tick 540 --exit > "$work/$name.log" 2>&1 \
        || fail "the $name walk failed: exit $?"
}

# black <name>: the largest share of one of its pictures that is black, in percent
black() {
    python3 - "$REPO/scripts/dev" "$work/$1"-*.png <<'PY'
import sys
sys.path.insert(0, sys.argv[1])
import png_hash
most = 0
for path in sys.argv[2:]:
    w, h, ch, px = png_hash.decode(path)
    spots = [i * ch for i in range(0, w * h, 7)]
    most = max(most, sum(max(px[p:p + 3]) < 14 for p in spots) * 100 // len(spots))
print(most)
PY
}

# shape <name>: "<largest extra> <largest change of it in a frame> <frames hidden> <pitches of
# the player's own>", from after the camera has been centred on
shape() {
    cam_tsv "$work/$1.log" | awk '
        NR == 1 { for (i = 1; i <= NF; i++) col[$i] = i; next }
        NR > 20 {
            o = $col["obs"]
            if (o > most) most = o
            if (NR > 21 && o - last > jump) jump = o - last
            if (NR > 21 && last - o > jump) jump = last - o
            if ($col["hid"] != 0) hidden++
            if (!($col["alpha"] in seen)) { seen[$col["alpha"]] = 1; pitches++ }
            last = o
        }
        END { print most + 0, jump + 0, hidden + 0, pitches + 0 }'
}

# own <name>: the camera's own state on every row, which the setting has to leave alone
own() {
    cam_tsv "$work/$1.log" | awk '
        NR == 1 { for (i = 1; i <= NF; i++) col[$i] = i; next }
        { print $col["add"], $col["beta"], $col["target"], $col["alpha"], $col["dist"] }'
}

for ground in 0 1; do
    walk "moon$ground" "cam_obstruct 1; cam_ground $ground" 75 18400 423 17100 1081 left 50 445 450 455 460 465
    walk "rock$ground" "cam_obstruct 1; cam_ground $ground" 105 25537 770 4174 1687 right 45 470 475 480 485 490
done
walk alone "cam_obstruct 0; cam_ground 1" 75 18400 423 17100 1081 left 50 445 450 455 460 465
walk open "cam_obstruct 1; cam_ground 1" 48 13312 3500 9216 512 right 45 500

moon_off="$(black moon0)"; moon_on="$(black moon1)"; moon_alone="$(black alone)"
rock_off="$(black rock0)"; rock_on="$(black rock1)"
[ "$moon_off" -ge 30 ] && [ "$rock_off" -ge 60 ] \
    || fail "with cam_ground off only $moon_off% and $rock_off% of the pictures is black: the routes missed the hills"
[ "$moon_on" -le 10 ] \
    || fail "beside the hill on the Moon $moon_on% of the picture is black with cam_ground on, $moon_off% with it off"
[ "$moon_alone" -le 10 ] \
    || fail "beside the hill on the Moon $moon_alone% of the picture is black with cam_ground on and cam_obstruct off"
[ "$rock_on" -le 45 ] \
    || fail "beside the rock $rock_on% of the picture is black with cam_ground on, $rock_off% with it off"

for name in moon rock; do
    read -r most jump hidden pitches <<< "$(shape "${name}1")"
    [ "$hidden" -eq 0 ] || fail "on the ${name} walk the hero was hidden on $hidden frame(s)"
    [ "$most" -ge 80 ] && [ "$jump" -le 40 ] \
        || fail "on the ${name} walk the extra pitch reached $most, by at most $jump in a frame: a tilt that eases was expected"
    [ "$pitches" -eq 1 ] || fail "on the ${name} walk the player's own pitch took $pitches values"
    [ "$(own "${name}0")" = "$(own "${name}1")" ] \
        || fail "on the ${name} walk the setting changed the camera's own state: it reached past the frame"
done

read -r most jump hidden pitches <<< "$(shape open)"
[ "$most" -eq 0 ] || fail "with no hill about the extra pitch was up to $most"

pass "black at most $moon_on% on the Moon ($moon_off% with cam_ground off, $moon_alone% without cam_obstruct) and $rock_on% by the rock ($rock_off%), the hero in view throughout and the camera's own state untouched; no tilt in the open"
