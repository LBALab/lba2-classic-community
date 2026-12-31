#!/usr/bin/env bash
# Center camera inside a scripted shot gives the view back until he leaves its box, with cam_zone_release on.
#
# A shot that holds the view answers no camera control: Enter, the pad's B and the mouse's middle
# button do nothing in its box. With cam_zone_release on, Center camera there releases the shot:
# the shot stays 600 ms more, then the frame glides out to the Auto camera's view behind the hero, that view is the player's for as
# long as he stays in the box, and going out and in again has the shot back. A shot that fires once
# is released the same way.
#
# The holding shot is cube 97's, on the bridge, walked into from the west; its box starts at
# x 11264. The one that fires once is cube 90's.
#
# The runs start from CAM_PLAIN, so nothing else blends or eases, with the shots' own blend back on
# at the length it ships with.
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: medium
TESTNAME=camzone_release
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

case "$(ctl_headless --exec 'varlist' --tick 2 --exit 2>/dev/null)" in
    *cam_zone_release*) ;;
    *) skip "binary has no cam_zone_release setting" ;;
esac

work="$(mktemp -d -t lba2-camzone-release-XXXXXX)"
trap 'rm -rf "$work"' EXIT

BOX=11264 # where the bridge shot's box starts, in x

# release_run <name> <cube> <cvars> <engine args...>: a settings folder per run, since the cfg
# written at exit carries every cvar into the next boot.
release_run() {
    local name="$1" cube="$2" cvars="$CAM_PLAIN; cam_shot_blend_ms 900; $3"
    shift 3
    LBA2_USER_DIR="$work/user-$name"
    export LBA2_USER_DIR
    mkdir -p "$LBA2_USER_DIR"
    ctl_headless --load "$CAM_SAVE" --fixed-dt 16 --exec "cube $cube" \
        --exec-at 15 "camtrace 1; cam_follow 1; $cvars" "$@" --exit > "$work/$name.log" 2>&1 \
        || fail "run $name failed: exit $?"
    cam_tsv "$LBA2_USER_DIR/adeline.log" > "$work/$name.tsv"
}

# bridge <name> <cvars> <engine args...>: into the bridge shot's box and to a stop in it. The shot
# has the view from about tick 145 and is there, blend and all, by tick 205.
bridge() {
    local name="$1" cvars="$2"
    shift 2
    release_run "$name" 97 "$cvars" --exec-at 20 "teleport 10000 2500 15600 1024" \
        --exec-at 100 "input up 60" "$@"
}

# A python reading of a run's table. Prints what it is asked.
#   states           who has the view, in order: "shot" while one holds it, "in" in the box of one
#                    that fired once, "free" otherwise; each with a * while a blend runs
#   behind           1 if the last row shows the camera's own view, behind the hero, and that is free
#   glide <n>        the n-th blend: "<rows> <starts on the view on screen> <largest yaw, pitch,
#                    look-at step>"; a new blend starts where the state changes under one
#   still <n>        how many rows of the n-th blend show the view it starts from
#   cut              the largest one-row change of the shown yaw after the first shot's own blend
#   entered <n>      his x on the row before the n-th time a shot takes the view, and on that row
#   differs <tsv>    the first row whose camera differs from that run's, -1 if none
read_run() {
    python3 - "$work/$1.tsv" "${@:2}" <<'PY'
import sys, math, csv
rows = list(csv.DictReader(open(sys.argv[1]), delimiter="\t"))
ask = sys.argv[2:]
I = lambda r, k: int(r[k])
SHOWN = ("sbeta", "salpha", "sdist", "sx", "sy", "sz")
def shown(r): return tuple(I(r, k) for k in SHOWN)
def own(r): return (I(r, "beta"), I(r, "alpha") + I(r, "obs"), I(r, "dist"), I(r, "vx"), I(r, "vy"), I(r, "vz"))
def turn(a, b):
    d = (I(b, "sbeta") - I(a, "sbeta")) % 4096
    return min(d, 4096 - d)
def look(a, b): return int(math.dist(shown(a)[3:], shown(b)[3:]))
who = ["shot" if I(r, "zone") else "in" if I(r, "inshot") else "free" for r in rows]
on = [I(r, "blend") > 0 for r in rows]
state = [w + ("*" if o else "") for w, o in zip(who, on)]
q = ask[0]
if q == "states":
    print(" ".join(s for i, s in enumerate(state) if i == 0 or s != state[i - 1]))
elif q == "behind":
    r = rows[-1]
    print(1 if who[-1] == "free" and not on[-1] and shown(r) == own(r) and r["beta"] == r["heroBeta"] else 0)
elif q == "glide":
    starts = [i for i in range(1, len(rows)) if on[i] and (not on[i - 1] or who[i] != who[i - 1])]
    a = starts[int(ask[1]) - 1]
    b = a
    while b < len(rows) and state[b] == state[a]:
        b += 1
    span = range(a, min(b + 1, len(rows)))
    print(b - a, 1 if shown(rows[a]) == shown(rows[a - 1]) else 0,
          max(turn(rows[i - 1], rows[i]) for i in span),
          max(abs(I(rows[i], "salpha") - I(rows[i - 1], "salpha")) for i in span),
          max(look(rows[i - 1], rows[i]) for i in span))
elif q == "still":
    starts = [i for i in range(1, len(rows)) if on[i] and (not on[i - 1] or who[i] != who[i - 1])]
    a = starts[int(ask[1]) - 1]
    b = a
    while shown(rows[b]) == shown(rows[a - 1]):
        b += 1
    print(b - a)
elif q == "cut":
    a = who.index("shot") + 1
    print(max(turn(rows[i - 1], rows[i]) for i in range(a, len(rows))))
elif q == "entered":
    takes = [i for i in range(1, len(rows)) if who[i] == "shot" and who[i - 1] != "shot"]
    i = takes[int(ask[1]) - 1]
    print(rows[i - 1]["hxw"], rows[i]["hxw"])
elif q == "differs":
    # `hid` is left out: it reports what the frame drew.
    other = list(csv.DictReader(open(ask[1]), delimiter="\t"))
    keys = [k for k in rows[0] if k != "hid"]
    n = min(len(rows), len(other))
    bad = next((i for i in range(n) if any(rows[i][k] != other[i][k] for k in keys)), -1)
    print(bad if bad >= 0 or len(rows) == len(other) else n)
PY
}

# goes <run> <what> <states>: who had the view over the run, and whether a blend ran.
goes() {
    local got
    got="$(read_run "$1" states)"
    [ "$got" = "$3" ] || fail "$2: the view went \"$got\", not \"$3\""
}

# glides <run> <n> <what> <rows>: the run's n-th blend starts on the view on screen, lasts about
# that many steps and moves no more than a glide does in any of them.
glides() {
    local what=$3 want=$4 n held yaw pitch look
    read -r n held yaw pitch look <<< "$(read_run "$1" glide "$2")"
    [ "$held" = 1 ] || fail "$what: the first frame did not show what the one before it did: the blend started off the screen"
    [ "$n" -ge "$((want - 2))" ] && [ "$n" -le "$((want + 2))" ] \
        || fail "$what: the blend ran for $n steps, not about $want"
    [ "$yaw" -le 60 ] && [ "$pitch" -le 20 ] && [ "$look" -le 400 ] \
        || fail "$what: the frame still jumped, by yaw $yaw, pitch $pitch, look-at $look in one step"
}

# holds <run> <n> <what>: the run's n-th blend shows the shot for HOLD steps before it moves.
HOLD=38 # 600 ms, of 16 ms steps
holds() {
    local still
    still="$(read_run "$1" still "$2")"
    [ "$still" -ge "$HOLD" ] && [ "$still" -le "$((HOLD + 4))" ] \
        || fail "$3: the shot stayed for $still steps, not about $HOLD"
}

ENTER=(--exec-at 230 "key enter 2" --tick 380)

# --- The shot keeps the view, with the setting at 0 ----------------------------------------------
bridge nopress "cam_zone_release 0" --tick 380
goes nopress "walking in" "free shot* shot"
bridge off "cam_zone_release 0" "${ENTER[@]}"
[ "$(read_run off differs "$work/nopress.tsv")" = -1 ] \
    || fail "with the setting at 0 Enter in the box changed the view from row $(read_run off differs "$work/nopress.tsv") on"

# --- Released ------------------------------------------------------------------------------------
bridge enter "cam_zone_release 1" "${ENTER[@]}"
goes enter "Enter in the box" "free shot* shot free* free"
holds enter 2 "Enter in the box"
glides enter 2 "Enter in the box" "$((HOLD + 57))" # the shots' 900 ms, of 16 ms steps
[ "$(read_run enter behind)" = 1 ] || fail "Enter in the box: the view did not end behind him"

# While the shot is still blending in, the glide out starts from there.
bridge early "cam_zone_release 1" --exec-at 180 "key enter 2" --tick 330
goes early "Enter while the shot blends in" "free shot* free* free"
[ "$(read_run early still 2)" -le 4 ] || fail "a shot still on its way in was held for $(read_run early still 2) steps"
glides early 2 "Enter while the shot blends in" 57

bridge middle "cam_zone_release 1" --exec-at 230 "mouse 0 0 40 4" --tick 380
goes middle "the middle button in the box" "free shot* shot free* free"
holds middle 2 "the middle button in the box"
glides middle 2 "the middle button in the box" "$((HOLD + 57))"

# The button kept down from outside is not asking for this shot: it has the view until the button
# goes down in the box.
bridge kept "cam_zone_release 1" --exec-at 90 "mouse 0 0 110 4" --exec-at 240 "mouse 0 0 4 4" --tick 380
goes kept "the middle button kept down from outside, then pressed" "free shot free* free"

# --- How long the glide is -----------------------------------------------------------------------
bridge own "cam_zone_release 1; cam_center_blend_ms 400" "${ENTER[@]}"
glides own 2 "with a length of Center camera's own" "$((HOLD + 25))"
# A second press while it is held goes to him without the wait.
bridge twice "cam_zone_release 1" --exec-at 230 "key enter 2" --exec-at 245 "key enter 2" --tick 280
goes twice "Enter twice" "free shot* shot free* free"
bridge cut "cam_zone_release 1; cam_shot_blend_ms 0" "${ENTER[@]}"
goes cut "with both lengths at 0" "free shot free"
[ "$(read_run cut cut)" -ge 400 ] \
    || fail "with both lengths at 0 the view moved by yaw $(read_run cut cut) at most: no cut, so the runs above blended nothing"

# --- Until he leaves the box ---------------------------------------------------------------------
# On through it first, then out and in again.
bridge again "cam_zone_release 1" --exec-at 210 "key enter 2" --exec-at 300 "input up 30" \
    --exec-at 360 "input down 130" --exec-at 520 "input up 120" --tick 720
goes again "out of the box and in again" "free shot* shot free* free shot* shot"
glides again 3 "in again" 57
read -r before after <<< "$(read_run again entered 2)"
[ "$before" -lt "$BOX" ] && [ "$after" -ge "$BOX" ] \
    || fail "the shot had the view back at x $before to $after, not at the edge of its box ($BOX)"

# Ground that dips under the box is not the way out: the school trail in cube 61 goes down under
# its shot's box and up again (test_camzone_under.sh).
release_run dip 61 "cam_zone_release 1" --exec-at 45 "teleport 11600 1500 17900 0" \
    --exec-at 60 "behaviour 0" --exec-at 75 "key enter 2" --exec-at 110 "input up 75" \
    --exec-at 195 "input down 120" --tick 340
dip="$(read_run dip states)"
case "$dip" in
    *"shot"*" free* free") ;;
    *) fail "under the released shot's box and back: the view went \"$dip\", so the shot had it again" ;;
esac

# A save made there is a save of that view, and a load shows it.
bridge saved "cam_zone_release 1" --exec-at 210 "key enter 2" --exec-at 320 "savebug released" \
    --exec-at 330 "loadbug released" --exec-at 350 "camtrace 1; zonelist" --tick 410
grep -q "Loading bug save: released" "$work/saved.log" || fail "the save was not loaded"
grep "camera .*flags=.*released" "$work/saved.log" | grep -q "<-- HERO" \
    || fail "after the load the zone he stands in is not listed as released"
goes saved "saved and loaded in a released shot" "free shot* shot free* free"

# A scene he comes back to has its shots back. (cam_zone_skip: the other scene starts in a box.)
bridge scene "cam_zone_release 1; cam_zone_skip 1" --exec-at 210 "key enter 2" --exec-at 320 "cube 90" \
    --exec-at 350 "cube 97" --exec-at 380 "teleport 14080 2500 15600 1024" --tick 490
goes scene "another scene and back" "free shot* shot free* free shot* shot"

# --- Where the Auto camera does not have the view --------------------------------------------------
# A cutscene's shot is the script's: it is shown, and is there after it.
bridge cinema "cam_zone_release 1" --exec-at 210 "key enter 2" --exec-at 330 "cinema 1" \
    --exec-at 360 "key enter 2" --exec-at 390 "cinema 0" --tick 430
goes cinema "a cutscene in a released shot" "free shot* shot free* free shot"

bridge classic "cam_zone_release 1; cam_follow 0" "${ENTER[@]}"
bridge classic_off "cam_zone_release 0; cam_follow 0" "${ENTER[@]}"
[ "$(read_run classic differs "$work/classic_off.tsv")" = -1 ] \
    || fail "the setting changed the classic camera's view, from row $(read_run classic differs "$work/classic_off.tsv") on"

# --- A shot that fires once ------------------------------------------------------------------------
# The scene starts in its box, so he goes out first.
LATCH=(--exec-at 40 "teleport 18000 3900 8000 1024" --exec-at 70 "teleport 13000 4000 8000 1024"
    --exec-at 200 "key enter 2" --tick 380)
release_run latch 90 "cam_zone_release 1" "${LATCH[@]}"
goes latch "Enter in the box of a shot that fires once" "in free shot* in* in free* free"
holds latch 3 "Enter in the box of a shot that fires once"
glides latch 3 "Enter in the box of a shot that fires once" "$((HOLD + 57))"
[ "$(read_run latch behind)" = 1 ] || fail "a shot that fires once, released: the view did not end behind him"

pass "Center camera takes the view back from a shot, by the key and by the mouse's button, and the shot has it again once he has left its box"
