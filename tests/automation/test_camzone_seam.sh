#!/usr/bin/env bash
# A scripted shot met on a walk over the seam between two outdoor scenes blends like one inside a scene; a fade and a door are still cuts.
#
# Nothing fades at such a seam: the picture of the scene the hero leaves is on screen when the
# next one is drawn, and it shows the same ground. A blend there has to start from that picture.
# The two scenes count their units from their own corners, 32768 apart, so the view it starts
# from has to be moved by that step first, or the frame sweeps across the map.
#
#   latch   cube 42 to 43, where a shot that fires once waits on the first frame in 43
#   shots   cube 45 to 47, from the box of a shot that holds the view into the box of another
#   under   cube 47 to 45, out of a shot's box while the blend into it is still running, to where
#           no shot waits: the blend goes on, and gives the view back
#   fade    the same with the horizon off, which fades the seam: nothing blends after it
#   door    out of a shot's box through a door, the blend still running: none runs indoors
#
# The first three are read at 7, 16 and 33 ms frames. A trace row is a simulation step, so the
# figures are the same at each.
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: medium
TESTNAME=camzone_seam
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

case "$(ctl_headless --exec 'varlist' --tick 2 --exit 2>/dev/null)" in
    *cam_shot_blend_ms*) ;;
    *) skip "binary has no cam_shot_blend_ms setting" ;;
esac

work="$(mktemp -d -t lba2-camzone-seam-XXXXXX)"
trap 'rm -rf "$work"' EXIT

# seam_run <name> <frame ms> <cvars> <cube> <teleport> <walk from> <ticks>
#
# Into <cube>, the hero put at <teleport> on tick 80 and walking on from <walk from>. The ticks
# are given for 16 ms frames and scaled, so a run covers the same time at any frame length. A
# settings folder per run, since the cfg written at exit carries every cvar into the next boot.
seam_run() {
    local name="$1" dt="$2" cvars="$3" cube="$4" spot="$5" walk="$6" ticks="$7"
    LBA2_USER_DIR="$work/user-$name"
    export LBA2_USER_DIR
    mkdir -p "$LBA2_USER_DIR"
    ctl_headless --load "$CAM_SAVE" --fixed-dt "$dt" \
        --exec "camtrace 1; godmode 1; $CAM_PLAIN; cam_follow 1; cam_hold_angle 1; $cvars" \
        --exec-at 20 "cube $cube" \
        --exec-at $((80 * 16 / dt)) "teleport $spot" \
        --exec-at $((walk * 16 / dt)) "input up 400" \
        --tick $((ticks * 16 / dt)) --exit > "$work/$name.log" 2>&1 || fail "run $name failed: exit $?"
    cam_tsv "$LBA2_USER_DIR/adeline.log" > "$work/$name.tsv"
}

latch_run() { seam_run "$1" "$2" "cam_shot_blend_ms $3" 42 "5000 250 19200 3072" 120 320; }
shots_run() { seam_run "$1" "$2" "cam_shot_blend_ms $3" 45 "31400 6200 12500 1024" 120 240; }
under_run() { seam_run "$1" "$2" "cam_shot_blend_ms $3" 47 "1000 7168 11430 2766" 81 200; }

# A python reading of a run's table, for the questions awk makes long. The seam is the last row on
# which the hero's position jumped by about a scene's width; the row before it is moved by that
# width before anything is compared, which is where its view lies in the new scene's units.
#   seam                   the row, -1 if he never crossed
#   at <row> <field>       a field of one row
#   jump <from> <to> <field>   the largest one-row change in a shown field over those rows
#                              (sbeta the short way round, look the look-at point's distance;
#                              rows recentred for a hidden hero are left out)
#   blendrows <from>       rows from there on with a blend running, until the first without
#   blending <from>        rows from there to the end with a blend running
#   settled <row>          1 if that row shows the camera's own view with no blend running
#   differs <tsv>          the first row whose camera state differs from that run's, -1 if none,
#                              read up to the first row that run recentred for a hidden hero
#   recentre               the first row recentred for a hidden hero, -1 if none
#   inside                 the first row in an interior, -1 if none
read_run() {
    python3 - "$work/$1.tsv" "${@:2}" <<'PY'
import sys, math
rows = list(__import__("csv").DictReader(open(sys.argv[1]), delimiter="\t"))
ask = sys.argv[2:]
WIDTH = 32768
I = lambda r, k: int(r[k])
seam = max([-1] + [i for i in range(1, len(rows)) if rows[i]["ext"] == rows[i - 1]["ext"] == "1"
                   and max(abs(I(rows[i], k) - I(rows[i - 1], k)) for k in ("hxw", "hzw")) > WIDTH / 2])
def moved(i):
    """Row i's shown view, in the units of the scene the walk ends in."""
    r = {k: I(rows[i], k) for k in ("sbeta", "salpha", "sdist", "sx", "sy", "sz")}
    if seam > 0 and i < seam:
        for k, h in (("sx", "hxw"), ("sz", "hzw")):
            r[k] += WIDTH * round((I(rows[seam], h) - I(rows[seam - 1], h)) / WIDTH)
    return r
def change(i, k):
    a, b = moved(i - 1), moved(i)
    if k == "sbeta":
        d = (b[k] - a[k]) % 4096
        return abs(d - 4096 if d > 2048 else d)
    if k == "look":
        return int(math.dist([a[c] for c in ("sx", "sy", "sz")], [b[c] for c in ("sx", "sy", "sz")]))
    return abs(b[k] - a[k])
def settled(r):
    return (I(r, "blend") == 0 and I(r, "sbeta") == I(r, "beta") and I(r, "salpha") == I(r, "alpha") + I(r, "obs")
            and all(I(r, s) == I(r, o) for s, o in (("sdist", "dist"), ("sx", "vx"), ("sy", "vy"), ("sz", "vz"))))
q = ask[0]
if q == "seam":
    print(seam)
elif q == "at":
    print(rows[int(ask[1])][ask[2]])
elif q == "jump":
    # A row the hidden-hero recovery recentred on is a cut made on purpose, not a jump. It waits
    # for the blend, and the settled view can hide him where one of these routes ends.
    print(max([0] + [change(i, ask[3]) for i in range(int(ask[1]), min(int(ask[2]), len(rows))) if rows[i]["hid"] != "3"]))
elif q == "blendrows":
    i = n = int(ask[1])
    while i < len(rows) and I(rows[i], "blend") > 0:
        i += 1
    print(i - n)
elif q == "blending":
    print(sum(1 for r in rows[int(ask[1]):] if I(r, "blend") > 0))
elif q == "settled":
    print(1 if settled(rows[int(ask[1])]) else 0)
elif q == "differs":
    # What the frame showed is left out, and so is `hid`, which reports what the frame drew.
    other = list(__import__("csv").DictReader(open(ask[1]), delimiter="\t"))
    skip = {"blend", "sbeta", "salpha", "sdist", "sx", "sy", "sz", "hid"}
    end = next((i for i, r in enumerate(other) if r["hid"] == "3"), min(len(rows), len(other)))
    print(next((i for i in range(end) if any(rows[i][k] != other[i][k] for k in rows[0] if k not in skip)), -1))
elif q == "recentre":
    print(next((i for i, r in enumerate(rows) if r["hid"] == "3"), -1))
elif q == "inside":
    print(next((i for i, r in enumerate(rows) if r["ext"] == "0"), -1))
PY
}

# crossed <name> -- the seam's row, which a run without a crossing fails on.
crossed() {
    local at
    at="$(read_run "$1" seam)"
    # The teleport and the console's change of scene jump as well, long before he walks.
    [ "$at" -gt 81 ] || fail "run $1: the hero never walked across the seam"
    printf '%s\n' "$at"
}

# --- The cuts, with the setting at 0 ----------------------------------------------------------
# What the blend is there to take away has to be there.
latch_run latch_cut 16 0
shots_run shots_cut 16 0
under_run under_cut 16 0
cuts=""
for route in latch shots under; do
    at="$(crossed "${route}_cut")" || { echo "$at"; exit 1; }
    yaw="$(read_run "${route}_cut" jump "$at" "$((at + 1))" sbeta)"
    look="$(read_run "${route}_cut" jump "$at" "$((at + 1))" look)"
    [ "$yaw" -ge 1000 ] || [ "$look" -ge 4000 ] \
        || fail "$route: with the setting at 0 the seam's frame turned $yaw and moved $look: no cut to blend"
    cuts="$cuts $route $yaw/$look,"
done

# --- The blends ---------------------------------------------------------------------------------
for dt in 7 16 33; do
    for route in latch shots under; do
        run="$route$dt"
        "${route}_run" "$run" "$dt" 900
        at="$(crossed "$run")" || { echo "$at"; exit 1; }

        # The route has to meet what it is for.
        zones="$(read_run "$run" at "$((at - 1))" zone)$(read_run "$run" at "$at" zone)"
        case "$route" in latch) want=01 ;; shots) want=11 ;; under) want=10 ;; esac
        [ "$zones" = "$want" ] \
            || fail "$run: a shot had the view on $zones of the seam's two rows, not $want: the route has moved"
        [ "$route" != under ] || [ "$(read_run "$run" at "$((at - 1))" blend)" -gt 16 ] \
            || fail "$run: the blend into the shot was over before the seam: the route has moved"

        n="$(read_run "$run" blendrows "$at")"
        # 900 ms of 16 ms steps.
        [ "$n" -ge 55 ] && [ "$n" -le 58 ] \
            || fail "$run: from the seam on the blend ran for $n steps, not about 56 (900 ms)"
        [ "$(read_run "$run" settled "$((at + n))")" = 1 ] \
            || fail "$run: the blend did not end on the camera's own view"

        # From the row before the seam to the first one past the blend.
        yaw="$(read_run "$run" jump "$at" "$((at + n + 1))" sbeta)"
        pitch="$(read_run "$run" jump "$at" "$((at + n + 1))" salpha)"
        dist="$(read_run "$run" jump "$at" "$((at + n + 1))" sdist)"
        look="$(read_run "$run" jump "$at" "$((at + n + 1))" look)"
        [ "$yaw" -le 60 ] && [ "$pitch" -le 20 ] && [ "$dist" -le 120 ] && [ "$look" -le 400 ] \
            || fail "$run: the frame still jumped: yaw $yaw, pitch $pitch, distance $dist, look-at $look in one step"
    done
done

# Only the frame changes: the camera's own state, and so the hero and the shots, is the run's
# with the setting at 0. The one exception is the hidden-hero recovery: it looks at what was drawn,
# so it waits for a blend to end, and the rows from its first recentre on are not compared.
for route in latch shots under; do
    recentred="$(read_run "${route}_cut" recentre)"
    [ "$recentred" = -1 ] || [ "$recentred" -gt $(($(crossed "${route}_cut") + 20)) ] \
        || fail "$route: the run with the setting at 0 recentres for a hidden hero on row $recentred: too little of it to compare"
    differs="$(read_run "${route}16" differs "$work/${route}_cut.tsv")"
    [ "$differs" = -1 ] \
        || fail "$route: the blend changed the camera's own state from row $differs on: it reached past the frame"
done

# --- Where the picture does not go on, neither does a blend --------------------------------------
# With the horizon off the seam fades to black and back.
seam_run fade 16 "cam_shot_blend_ms 900; horizon 0" 47 "1000 7168 11430 2766" 81 200
at="$(crossed fade)" || { echo "$at"; exit 1; }
[ "$(read_run fade at "$((at - 1))" blend)" -gt 16 ] || fail "fade: no blend was running before the seam"
[ "$(read_run fade blending "$at")" = 0 ] \
    || fail "fade: a blend ran on $(read_run fade blending "$at") rows after a seam that fades"
[ "$(read_run fade settled "$at")" = 1 ] || fail "fade: the first frame after the fade is not the camera's own view"

seam_run door 16 "cam_shot_blend_ms 900" 47 "29900 6400 6350 0" 81 200
at="$(read_run door inside)"
[ "$at" -gt 81 ] || fail "door: the hero never went in"
[ "$(read_run door at "$((at - 1))" blend)" -gt 16 ] || fail "door: no blend was running when he went in"
[ "$(read_run door blending "$at")" = 0 ] \
    || fail "door: a blend ran on $(read_run door blending "$at") rows inside the building"

pass "the one-frame jumps at the seam (yaw/look-at:${cuts%,}) are blended over 900 ms at 7, 16 and 33 ms frames, from the view on screen; a fade and a door are cuts"
