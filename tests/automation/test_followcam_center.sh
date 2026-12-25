#!/usr/bin/env bash
# Center camera with the Auto camera on is a glide behind the hero with cam_center_blend_ms on, not a cut.
#
# Enter, the pad's B and the mouse's middle button put the look-at point, the distance, the yaw
# and the pitch behind the hero, all in one frame. With cam_center_blend_ms above 0 the frame
# shows a blend from the view on screen to that one over so many milliseconds. Only the frame:
# the camera's own state, which everything else reads, is what the cut leaves.
#
# The scene is the camera fixtures' own (cube 97), on an open piece of ground, with the camera
# turned and tilted away from him first.
#
# The runs start from CAM_PLAIN, so nothing else blends or eases, apart from the ones that say they
# are as shipped.
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: medium
TESTNAME=followcam_center
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

case "$(ctl_headless --exec 'varlist' --tick 2 --exit 2>/dev/null)" in
    *cam_center_blend_ms*) ;;
    *) skip "binary has no cam_center_blend_ms setting" ;;
esac

work="$(mktemp -d -t lba2-followcam-center-XXXXXX)"
trap 'rm -rf "$work"' EXIT

# center_run <name> <cvars> <engine args...>: a settings folder per run, since the cfg
# written at exit carries every cvar into the next boot.
center_run() {
    local name="$1" cvars="$CAM_PLAIN; $2"
    case "$2" in "as shipped"*) cvars="camtrace 1${2#as shipped}" ;; esac
    shift 2
    LBA2_USER_DIR="$work/user-$name"
    export LBA2_USER_DIR
    mkdir -p "$LBA2_USER_DIR"
    ctl_headless --load "$CAM_SAVE" --exec "cube 97" \
        --exec-at 15 "camtrace 1; cam_follow 1; $cvars" "$@" --exit > "$work/$name.log" 2>&1 \
        || fail "run $name failed: exit $?"
    cam_tsv "$LBA2_USER_DIR/adeline.log" > "$work/$name.tsv"
}

# A python reading of a run's table. Prints what it is asked.
#   first            the first row with a blend running, -1 if none
#   blends           how many blends ran, one after another
#   blendrows <row>  rows from there on with a blend running, until the first without
#   startsheld <row> 1 if that row shows what the row before it showed
#   settled <row>    1 if that row shows the camera's own view with no blend running
#   mismatch         rows on which the frame shows something other than the camera's own state
#   jump <from> <to> <field>  the largest one-row change in a shown field over those rows
#                    (sbeta the short way round, look the look-at point's distance)
#   differs <tsv>    the first row whose camera state differs from that run's, -1 if none
read_run() {
    python3 - "$work/$1.tsv" "${@:2}" <<'PY'
import sys, math, csv
rows = list(csv.DictReader(open(sys.argv[1]), delimiter="\t"))
ask = sys.argv[2:]
I = lambda r, k: int(r[k])
def shown(r): return (I(r, "sbeta"), I(r, "salpha"), I(r, "sdist"), I(r, "sx"), I(r, "sy"), I(r, "sz"))
def own(r): return (I(r, "beta"), I(r, "alpha") + I(r, "obs"), I(r, "dist"), I(r, "vx"), I(r, "vy"), I(r, "vz"))
def change(a, b, k):
    if k == "sbeta":
        d = (I(b, k) - I(a, k)) % 4096
        return abs(d - 4096 if d > 2048 else d)
    if k == "look":
        return int(math.dist([I(a, c) for c in ("sx", "sy", "sz")], [I(b, c) for c in ("sx", "sy", "sz")]))
    return abs(I(b, k) - I(a, k))
on = [I(r, "blend") > 0 for r in rows]
q = ask[0]
if q == "first":
    print(on.index(True) if True in on else -1)
elif q == "blends":
    print(sum(1 for i in range(len(on)) if on[i] and not (i and on[i - 1])))
elif q == "blendrows":
    i = n = int(ask[1])
    while i < len(rows) and on[i]:
        i += 1
    print(i - n)
elif q == "startsheld":
    i = int(ask[1])
    print(1 if shown(rows[i]) == shown(rows[i - 1]) else 0)
elif q == "settled":
    i = int(ask[1])
    print(1 if shown(rows[i]) == own(rows[i]) and not on[i] else 0)
elif q == "mismatch":
    print(sum(1 for r in rows if shown(r) != own(r)))
elif q == "jump":
    lo, hi, k = int(ask[1]), int(ask[2]), ask[3]
    print(max([0] + [change(rows[i - 1], rows[i], k) for i in range(max(lo, 1), min(hi, len(rows)))]))
elif q == "differs":
    # What the frame showed is left out, and so is `hid`, which reports what the frame drew.
    other = list(csv.DictReader(open(ask[1]), delimiter="\t"))
    skip = {"blend", "sbeta", "salpha", "sdist", "sx", "sy", "sz", "hid"}
    keys = [k for k in rows[0] if k not in skip]
    n = min(len(rows), len(other))
    bad = next((i for i in range(n) if any(rows[i][k] != other[i][k] for k in keys)), -1)
    print(bad if bad >= 0 or len(rows) == len(other) else n)
PY
}

# glides <run> <what> <steps> <yaw> <pitch> <look>: the run's first blend starts on the view on
# screen, lasts about that many steps, moves no more than so much in one, and ends on the
# camera's own view.
glides() {
    local run=$1 what=$2 steps=$3 at n k most got
    at="$(read_run "$run" first)"
    [ "$at" -gt 0 ] || fail "$what: no blend ran"
    [ "$(read_run "$run" startsheld "$at")" = 1 ] \
        || fail "$what: the first frame did not show what the one before it did: the blend started off the screen"
    n="$(read_run "$run" blendrows "$at")"
    [ "$n" -ge "$((steps - 2))" ] && [ "$n" -le "$((steps + 2))" ] \
        || fail "$what: the blend ran for $n steps, not about $steps"
    [ "$(read_run "$run" settled "$((at + n))")" = 1 ] \
        || fail "$what: the blend did not end on the camera's own view"
    for k in "sbeta $4" "salpha $5" "look $6"; do
        most=${k#* } k=${k% *}
        got="$(read_run "$run" jump "$at" "$((at + n + 1))" "$k")"
        [ "$got" -le "$most" ] || fail "$what: the frame still jumped, $k by $got in one step"
    done
}

SPOT=(--exec-at 40 "teleport 10000 2500 15600 1024")
AWAY=("${SPOT[@]}" --exec-at 80 "camnudge 40 5 30") # the camera turned and tilted by hand
PRESS=("${AWAY[@]}" --exec-at 130 "key enter 2" --tick 190)

# --- The cut, with the setting at 0 -----------------------------------------------------------
center_run cut "cam_center_blend_ms 0" --fixed-dt 16 "${PRESS[@]}"

[ "$(read_run cut first)" = -1 ] || fail "with the setting at 0 a blend ran"
[ "$(read_run cut mismatch)" = 0 ] \
    || fail "with the setting at 0 the frame showed something other than the camera on $(read_run cut mismatch) rows"
yaw_cut="$(read_run cut jump 100 190 sbeta)"
look_cut="$(read_run cut jump 100 190 look)"
[ "$yaw_cut" -ge 1000 ] && [ "$look_cut" -ge 1000 ] \
    || fail "with the setting at 0 Center camera moved the view by yaw $yaw_cut, look-at $look_cut: no cut to blend"

# --- The glide ----------------------------------------------------------------------------------
center_run glide "cam_center_blend_ms 400" --fixed-dt 16 "${PRESS[@]}"
glides glide "Enter" 25 150 20 400 # 400 ms of 16 ms steps
[ "$(read_run glide differs "$work/cut.tsv")" = -1 ] \
    || fail "the blend changed the camera's own state from row $(read_run glide differs "$work/cut.tsv") on: it reached past the frame"

# The key is read on the frame's clock and the blend runs on the step's: a frame of two steps.
center_run slow "cam_center_blend_ms 400" --fixed-dt 33 \
    --exec-at 28 "teleport 10000 2500 15600 1024" --exec-at 48 "camnudge 40 5 30" \
    --exec-at 85 "key enter 2" --tick 125
glides slow "Enter at 33 ms a frame" 25 150 20 400

# Pressed again before it is there, it starts over from the view on screen: one blend, longer.
center_run twice "cam_center_blend_ms 400" --fixed-dt 16 "${PRESS[@]}" --exec-at 138 "key enter 2"
glides twice "Enter twice, 8 steps apart" 33 150 20 400

# The middle button asks again on every step it is down, and that is one blend, not one a step.
center_run middle "cam_center_blend_ms 400" --fixed-dt 16 "${AWAY[@]}" --exec-at 130 "mouse 0 0 60 4" --tick 230
glides middle "the middle button held for 60 steps" 25 150 20 400
[ "$(read_run middle blends)" = 1 ] || fail "the middle button, held, ran $(read_run middle blends) blends"

# --- The camera in front of him, who turns ------------------------------------------------------
# A little under half a turn to go, and he turns through the rest of it during the blend, so the
# shortest way round changes sides in the middle. The blend keeps to the side it took. Two quarter
# turns (Backspace, scancode 42) and a nudge put the camera there; with cam_world_anchor off the
# camera's own yaw turns with him.
for way in "6 right" "-6 left"; do
    side=${way#* }
    center_run "front_$side" "as shipped; cam_world_anchor 0; cam_center_blend_ms 400" --fixed-dt 16 \
        "${SPOT[@]}" --exec-at 80 "key 42 2" --exec-at 90 "key 42 2" \
        --exec-at 98 "camnudge ${way% *} 0 10" --exec-at 126 "key enter 2" \
        --exec-at 128 "key $side 60" --tick 200
    glides "front_$side" "turning $side with the camera in front of him" 25 200 20 400
done

# --- As shipped ----------------------------------------------------------------------------------
center_run shipped "as shipped" --fixed-dt 16 "${PRESS[@]}"
[ "$(read_run shipped first)" = -1 ] || fail "as shipped, Center camera is not a cut"
center_run shipped_glide "as shipped; cam_center_blend_ms 400" --fixed-dt 16 "${PRESS[@]}"
glides shipped_glide "Enter, the rest as shipped" 25 150 20 400
[ "$(read_run shipped_glide differs "$work/shipped.tsv")" = -1 ] \
    || fail "as shipped, the blend changed the camera's own state from row $(read_run shipped_glide differs "$work/shipped.tsv") on"

pass "a cut of $yaw_cut yaw units and $look_cut look-at units is a glide of 400 ms from the view on screen, by the key and by the mouse's button"
