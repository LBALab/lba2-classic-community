#!/usr/bin/env bash
# Closing a sign blends back from the shot it showed over cam_sign_blend_ms, whatever a zone's shot takes.
#
# Two things open a scripted shot: the hero stepping into a camera zone's box, which holds the
# view while he is inside, and a sign that names a camera zone, which shows that zone's shot
# under its message and gives the view back when the message closes. Both take
# cam_shot_blend_ms to give it back. cam_sign_blend_ms above 0 is the sign's own length; 0, as
# shipped, leaves it the zones'.
#
# The route has one of each, in the corpus save's own scene (cube 97): the sign by the fence,
# read from the west, then the covered bridge, walked onto and off again.
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: medium
TESTNAME=camzone_sign
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

case "$(ctl_headless --exec 'varlist' --tick 2 --exit 2>/dev/null)" in
    *cam_sign_blend_ms*) ;;
    *) skip "binary has no cam_sign_blend_ms setting" ;;
esac

work="$(mktemp -d -t lba2-camzone-sign-XXXXXX)"
trap 'rm -rf "$work"' EXIT

# sign_run <name> <cvars>
#
# West of the sign facing it, read it (tick 60) and close it; then west of the bridge facing
# east, onto it (the shot fires about tick 273), round, and off it (it lets go about tick 579).
# A settings folder per run, since the cfg written at exit carries every cvar into the next boot.
sign_run() {
    local name="$1" cvars="$2"
    LBA2_USER_DIR="$work/user-$name"
    export LBA2_USER_DIR
    mkdir -p "$LBA2_USER_DIR"
    ctl_headless --load "$CAM_SAVE" --fixed-dt 16 \
        --exec "cube 97; skipmodals 1" \
        --exec-at 15 "camtrace 1; cam_follow 1; $cvars" \
        --exec-at 20 "teleport 24700 2450 13100 1024" \
        --exec-at 60 "input search 1" \
        --exec-at 175 "teleport 10000 2500 15600 1024" \
        --exec-at 230 "input up 60" \
        --exec-at 380 "input left 100" \
        --exec-at 490 "input up 120" \
        --tick 690 --exit > "$work/$name.log" 2>&1 || fail "run $name failed: exit $?"
    # The run's own log, not the capture: this counts steps, and a record the console's echo
    # cut in the capture would be a step missing.
    cam_tsv "$LBA2_USER_DIR/adeline.log" > "$work/$name.tsv"
}

# read_sign <name> [other]: into the variables named here,
#   opened closed in out   the rows the sign's shot took the view and gave it back on, and the bridge's
#   whole                  1 if the sign's shot was shown as written on the row it opened
#   sign onto off          how many rows from closed, in and out a blend ran for
#   dist look              how far the shown distance and look-at point moved on the row the sign closed
#   differs                the first row whose camera state is not run <other>'s, -1 if none
read_sign() {
    local got
    got="$(python3 - "$work/$1.tsv" "$work/${2:-$1}.tsv" <<'PY'
import csv, math, sys
rows, other = (list(csv.DictReader(open(p), delimiter="\t")) for p in sys.argv[1:3])
at = [i for i in range(1, len(rows)) if rows[i]["zone"] != rows[i - 1]["zone"]]
if [rows[i]["zone"] for i in at] != ["1", "0", "1", "0"]:
    sys.exit("the view changed hands on rows %s, not twice there and back: the route missed the sign or the bridge" % at)
I = lambda r, k: int(r[k])
def blend(i):
    n = i
    while n < len(rows) and I(rows[n], "blend") > 0:
        n += 1
    return n - i
opened, closed, came, left = at
r, was, now = rows[opened], rows[closed - 1], rows[closed]
whole = I(r, "blend") == 0 and [r[k] for k in ("sbeta", "sdist", "sx", "sy", "sz")] == [r[k] for k in ("beta", "dist", "vx", "vy", "vz")]
dist = abs(I(now, "sdist") - I(was, "sdist"))
look = int(math.dist([I(was, k) for k in ("sx", "sy", "sz")], [I(now, k) for k in ("sx", "sy", "sz")]))
# What the frame showed is left out, and so is `hid`, which reports what the frame drew.
keys = [k for k in rows[0] if k not in ("blend", "sbeta", "salpha", "sdist", "sx", "sy", "sz", "hid")]
differs = next((i for i in range(max(len(rows), len(other))) if i >= min(len(rows), len(other))
                or any(rows[i][k] != other[i][k] for k in keys)), -1)
print("opened=%d closed=%d in=%d out=%d whole=%d sign=%d onto=%d off=%d dist=%d look=%d differs=%d" %
      (opened, closed, came, left, whole, blend(closed), blend(came), blend(left), dist, look, differs))
PY
)" || fail "run $1 could not be read"
    eval "$got"
}

# expect <run> <what> <rows> <ms>: a blend of that many milliseconds in 16 ms steps, give or
# take the ones it starts and ends on.
expect() {
    [ "$3" -ge $(($4 / 16 - 1)) ] && [ "$3" -le $(($4 / 16 + 2)) ] \
        || fail "$1: $2 blended for $3 steps, not about $(($4 / 16)) ($4 ms)"
}

# --- The cut, with both at 0: what there is to blend ------------------------------------------
sign_run cut "cam_shot_blend_ms 0; cam_sign_blend_ms 0"
read_sign cut
[ "$sign" = 0 ] && [ "$onto" = 0 ] && [ "$off" = 0 ] \
    || fail "with both settings at 0 a blend ran (sign $sign, bridge $onto and $off steps)"
[ "$dist" -ge 1000 ] && [ "$look" -ge 1000 ] \
    || fail "with both settings at 0 closing the sign moved the view by only $dist of distance and $look of look-at point: no cut to blend"

# --- One length, with the sign's at 0 ------------------------------------------------------------
sign_run one "cam_shot_blend_ms 1600; cam_sign_blend_ms 0"
read_sign one cut
expect "cam_sign_blend_ms 0" "the sign" "$sign" 1600
expect "cam_sign_blend_ms 0" "the way onto the bridge" "$onto" 1600
expect "cam_sign_blend_ms 0" "the way off the bridge" "$off" 1600

# --- The two apart ---------------------------------------------------------------------------------
sign_run two "cam_shot_blend_ms 1600; cam_sign_blend_ms 600"
read_sign two cut
[ "$whole" = 1 ] || fail "the sign's shot was not shown whole on the step it opened"
expect "cam_sign_blend_ms 600" "the sign" "$sign" 600
expect "cam_sign_blend_ms 600" "the way onto the bridge" "$onto" 1600
expect "cam_sign_blend_ms 600" "the way off the bridge" "$off" 1600
[ "$dist" = 0 ] && [ "$look" = 0 ] \
    || fail "closing the sign jumped by $dist of distance and $look of look-at point before the blend: it started off the screen"
# Only the frame changes: the camera's own state is the cut's on every row.
[ "$differs" = -1 ] || fail "the two lengths changed the camera's own state from row $differs on"

# --- The sign's alone, the zones' shots cut --------------------------------------------------------
sign_run alone "cam_shot_blend_ms 0; cam_sign_blend_ms 600"
read_sign alone cut
expect "cam_shot_blend_ms 0" "the sign" "$sign" 600
[ "$onto" = 0 ] && [ "$off" = 0 ] \
    || fail "with cam_shot_blend_ms 0 the bridge's shot blended for $onto and $off steps: it took the sign's length"

pass "closing a sign blends over cam_sign_blend_ms and a zone's shot over cam_shot_blend_ms, and at 0 the sign takes the zones' length"
