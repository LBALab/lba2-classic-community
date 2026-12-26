#!/usr/bin/env bash
# A blend between two shots goes over what would hide the hero on its way, with cam_obstruct on.
#
# A blend turns the view from one shot to another through angles neither was written for. At the
# School of Magic (cube 61), from the shot at the face-shaped entrance to the trail's, it is 142
# degrees, and for half a second in the middle a cliff is between the camera and the hero. With
# cam_obstruct on the pitch rises over the cliff on the way: by nothing at either end, so both
# shots are met as they were written.
#
# Two more in the same run of things:
# - A swing as large that nothing is in the way of (154 degrees, the other side of the same
#   scene) is drawn the same with the setting on or off.
# - A shot from below writes its pitch as just under a whole turn (cube 103). The blend to it dips
#   through level; it does not go up over the hero's head and down the other side.
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: medium
TESTNAME=camzone_blend_hidden
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

case "$(ctl_headless --exec 'varlist' --tick 2 --exit 2>/dev/null)" in
    *cam_shot_blend_ms*) ;;
    *) skip "binary has no cam_shot_blend_ms setting" ;;
esac

work="$(mktemp -d -t lba2-camzone-blend-hidden-XXXXXX)"
trap 'rm -rf "$work"' EXIT

# swing_run <name> <cam_obstruct> <cube> <teleport>: put the hero before the edge between two
# shots, facing it, and walk him over it. A settings folder per run, since the cfg written at
# exit carries every cvar into the next boot.
swing_run() {
    LBA2_USER_DIR="$work/user-$1"
    export LBA2_USER_DIR
    mkdir -p "$LBA2_USER_DIR"
    ctl_headless --load "$CAM_SAVE" --fixed-dt 16 \
        --exec "camtrace 1; cam_follow 1; cam_shot_blend_ms 900; cam_obstruct $2" \
        --exec-at 20 "cube $3" \
        --exec-at 60 "teleport $4" \
        --exec-at 120 "input up 120" \
        --tick 260 --exit > "$work/$1.out" 2>&1 || fail "run $1 failed: exit $?"
    cam_tsv "$LBA2_USER_DIR/adeline.log" > "$work/$1.tsv"
}

# read_run <name> <question> [name]: about the blend the walk starts, the first one that starts
# after row 125.
#   swing         how far the shown yaw turned over it, and its length in rows
#   hidden        rows of it whose picture had the hero hidden (a row's hid is the picture before)
#   pitch         the lowest and highest pitch shown, below level as a negative number, and the
#                 largest one-row change
#   ends          1 if it starts on the view before it and ends on the camera's own
#   turns         how many times the pitch changed direction
#   differs <name>  rows on which the frame differs from that run's in anything but the pitch
#   pitchdiffers <name>  rows on which the pitch does
read_run() {
    python3 - "$work" "$@" <<'PY'
import sys
def load(n): return list(__import__("csv").DictReader(open(f"{sys.argv[1]}/{n}.tsv"), delimiter="\t"))
rows = load(sys.argv[2]); ask = sys.argv[3:]
I = lambda r, k: int(r[k])
def turn(d):
    d %= 4096
    return d - 4096 if d > 2048 else d
def shown(r): return (I(r, "sbeta"), I(r, "salpha"), I(r, "sdist"), I(r, "sx"), I(r, "sy"), I(r, "sz"))
def own(r): return (I(r, "beta"), I(r, "alpha") + I(r, "obs"), I(r, "dist"), I(r, "vx"), I(r, "vy"), I(r, "vz"))
a = next((i for i in range(126, len(rows)) if I(rows[i], "blend") > 0 and I(rows[i - 1], "blend") == 0), -1)
if a < 0:
    print("-1 -1 -1"); sys.exit()
b = a
while b < len(rows) and I(rows[b], "blend") > 0:
    b += 1
q = ask[0]
if q == "swing":
    print(abs(sum(turn(I(rows[i], "sbeta") - I(rows[i - 1], "sbeta")) for i in range(a, b + 1))), b - a)
elif q == "hidden":
    print(sum(1 for r in rows[a + 1:b + 1] if I(r, "hid") > 0))
elif q == "pitch":
    p = [turn(I(r, "salpha")) for r in rows[a - 1:b + 1]]
    print(min(p), max(p), max(abs(turn(y - x)) for x, y in zip(p, p[1:])))
elif q == "ends":
    print(1 if shown(rows[a]) == shown(rows[a - 1]) and shown(rows[b]) == own(rows[b]) else 0)
elif q == "turns":
    p = [turn(I(r, "salpha")) for r in rows[a - 1:b + 1]]
    d = [y - x for x, y in zip(p, p[1:]) if y != x]
    print(sum(1 for x, y in zip(d, d[1:]) if (x > 0) != (y > 0)))
elif q in ("differs", "pitchdiffers"):
    other = load(ask[1])
    pick = (lambda s: s[1]) if q == "pitchdiffers" else (lambda s: s[:1] + s[2:])
    print(sum(1 for i in range(a, b + 1) if i >= len(other) or pick(shown(rows[i])) != pick(shown(other[i]))))
PY
}

# --- The cliff in the middle of the swing ---------------------------------------------------------
FACE="10500 1200 23300 1024"
swing_run face_off 0 61 "$FACE"
swing_run face_on 1 61 "$FACE"

read -r swing n <<< "$(read_run face_off swing)"
[ "$swing" -ge 1500 ] && [ "$n" -ge 50 ] \
    || fail "from the entrance's shot to the trail's the view turned $swing over $n rows: the route missed the edge between them"
hidden_off="$(read_run face_off hidden)"
[ "$hidden_off" -ge 20 ] \
    || fail "with cam_obstruct 0 he was hidden on only $hidden_off rows of the blend: nothing is in the way to answer"
hidden_on="$(read_run face_on hidden)"
[ "$hidden_on" -le 2 ] \
    || fail "he was hidden on $hidden_on rows of the blend ($hidden_off with cam_obstruct 0): the cliff went unanswered"
read -r _ top step <<< "$(read_run face_on pitch)"
[ "$top" -le 800 ] && [ "$step" -le 50 ] \
    || fail "the pitch went to $top, by up to $step in one row: a lurch, not a rise"
[ "$(read_run face_on turns)" -le 1 ] \
    || fail "the pitch changed direction $(read_run face_on turns) times: it should go up once and come down once"
[ "$(read_run face_on ends)" = 1 ] \
    || fail "the blend did not start on the view before it or did not end on the shot as written"
[ "$(read_run face_on differs face_off)" = 0 ] \
    || fail "on $(read_run face_on differs face_off) rows more than the pitch changed"

# --- A swing with nothing in the way --------------------------------------------------------------
CLEAR="22404 423 16260 3072"
swing_run clear_off 0 61 "$CLEAR"
swing_run clear_on 1 61 "$CLEAR"

read -r swing_c n <<< "$(read_run clear_off swing)"
[ "$swing_c" -ge 1600 ] && [ "$(read_run clear_off hidden)" = 0 ] \
    || fail "the clear swing turned $swing_c with him hidden on $(read_run clear_off hidden) rows: not the swing this is about"
[ "$(read_run clear_on differs clear_off)" = 0 ] && [ "$(read_run clear_on pitchdiffers clear_off)" = 0 ] \
    || fail "a swing with nothing in the way changed: the pitch on $(read_run clear_on pitchdiffers clear_off) rows, the rest on $(read_run clear_on differs clear_off)"

# --- A shot from below ------------------------------------------------------------------------------
swing_run below 1 103 "11328 9590 17796 2048"
read -r _ n <<< "$(read_run below swing)"
read -r low high step <<< "$(read_run below pitch)"
[ "$n" -ge 50 ] && [ "$low" -lt 0 ] \
    || fail "in cube 103 the blend ran $n rows and its lowest pitch was $low: the route missed the shot from below"
[ "$high" -le 600 ] && [ "$step" -le 50 ] \
    || fail "the blend to a shot from below went by a pitch of $high, by up to $step in one row: over the hero's head"

pass "the 142-degree swing at the School of Magic hides him on $hidden_on rows (cam_obstruct 0: $hidden_off) with the pitch up to $top, a clear swing is unchanged, and a shot from below is met through level"
