#!/usr/bin/env bash
# With cam_sign_glide on, a sign's text opens at once and the view glides into its shot behind it.
#
# The pictures are what is tested, since nothing else tells: while a message is up the game's own
# steps stand still. The same sign is read with the setting off and on. With it on the first
# pictures are of the way there, the text among them, and from the glide's end on every picture is
# the one the cut shows: box, letters, speaker and scene. What is left behind is the same too.
# Tier: medium
TESTNAME="camzone_sign_glide"
set -u
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck
case "$(ctl_headless --exec 'help cam_sign_glide' --tick 2 --exit 2>/dev/null)" in
    *cam_sign_glide*) ;;
    *) skip "binary has no cam_sign_glide setting" ;;
esac
python3 -c 'import zlib' 2>/dev/null || skip "python3 without zlib"

work="$(mktemp -d -t lba2-sign-glide-XXXXXX)"
trap 'rm -rf "$work"' EXIT

# sign_run <name> <0|1> <command that lets the message go on>
sign_run() {
    LBA2_USER_DIR="$work/user-$1"
    export LBA2_USER_DIR
    mkdir -p "$LBA2_USER_DIR" "$work/$1"
    ctl_headless --load "$CAM_SAVE" --fixed-dt 16 --resolution 1280x720 \
        --exec "cube 97; skipmodals 0" \
        --exec-at 15 "cam_follow 1; cam_shot_blend_ms 600; cam_sign_glide $2" \
        --exec-at 20 "teleport 24700 2450 13100 1024" \
        --exec-at 55 "camtrace 1; framedump $work/$1" \
        --exec-at 60 "input search 1; $3; key esc 2" \
        --tick 150 --exit > "$work/$1.log" 2>&1 || fail "run $1 failed: exit $?"
    cam_tsv "$LBA2_USER_DIR/adeline.log" > "$work/$1.tsv"
}
sign_run cut 0 "waitfor dialog; wait 20 polls"
sign_run glide 1 "waitfor dialog; wait 20 polls"
sign_run early 1 "wait 15 polls"

got="$(python3 - "$work" <<'PY'
import csv, os, sys
w = sys.argv[1]
def shots(n):
    return [open(os.path.join(w, n, f), "rb").read() for f in sorted(os.listdir(os.path.join(w, n)))]
def rows(n):
    return list(csv.DictReader(open(os.path.join(w, n + ".tsv")), delimiter="\t"))
cut, glide = shots("cut"), shots("glide")
if len(cut) != len(glide):
    sys.exit("%d pictures with the cut, %d with the glide" % (len(cut), len(glide)))
differ = [i for i in range(len(cut)) if cut[i] != glide[i]]
if not 30 <= len(differ) <= 50:
    sys.exit("%d pictures differ from the cut's, not the 38 or so of a 600 ms glide" % len(differ))
if differ != list(range(differ[0], differ[0] + len(differ))):
    sys.exit("pictures differ again after the glide: %s" % differ)
own = ("beta", "alpha", "dist", "vx", "vy", "vz", "hxw", "hzw", "heroBeta", "zone", "forced", "loan")
a = rows("cut")
for n in ("glide", "early"):
    b = rows(n)
    if [[r[k] for k in own] for r in a] != [[r[k] for k in own] for r in b]:
        sys.exit("run %s left the camera or the hero in another state" % n)
# Closed on the way, the view goes on from there: no step of it is larger than the glide's own.
e = rows("early")
at = next(i for i in range(1, len(e)) if e[i]["zone"] == "0" and e[i - 1]["zone"] == "1")
step = lambda r, q: max(abs(int(r[k]) - int(q[k])) for k in ("sx", "sy", "sz", "sdist"))
jump, whole = step(e[at], e[at - 1]), step(rows("cut")[at], rows("cut")[0])
if jump * 4 > whole:
    sys.exit("closed on the way, the view jumped %d of %d" % (jump, whole))
print(len(differ), jump, whole)
PY
)" || fail "$got"
pass "the text opens over a glide of ${got%% *} pictures, then every picture and the state are the cut's; closed on the way, it goes on from there"
