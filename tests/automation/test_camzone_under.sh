#!/usr/bin/env bash
# A shot that holds the view stays on screen where the ground dips out of its box.
#
# The boxes of the camera zones stand over sloping ground. On the trail from the graveyard to
# the School of Magic (cube 61) the ground goes under the floor of zone 15's box a little before
# zone 18's begins: for five hundred units the hero is in no box, a few units to 255 under one.
# The classic camera leaves the view where the shot put it. The Auto camera has to do the same
# there, and not swing round behind the hero and back.
#
# What is asserted is the classic camera's own answer on the same walk, so no number here has to
# follow a retuned blend. The rest says where that ends: the player's own camera input takes the
# view, and so does ground that is no dip but a place of its own, further under a box or a walk away
# from where he left it.
#
# As shipped, not from CAM_PLAIN: this is about the settings a player has.
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: medium
TESTNAME=camzone_under
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

work="$(mktemp -d -t lba2-camzone-under-XXXXXX)"
trap 'rm -rf "$work"; _lib_cleanup' EXIT

# trail_run <name> <cvars> <ticks of walking> [extra engine args...]
#
# In zone 15's box facing the School, down the trail: out of the box at z 18432, in zone 18's
# from 18944. A settings folder per run, since the cfg written at exit carries every cvar into
# the next boot. The table is read from the run's own log, in which no record is cut.
trail_run() {
    local name="$1" cvars="$2" walk="$3"
    shift 3
    mkdir -p "$work/user-$name"
    LBA2_USER_DIR="$work/user-$name" ctl_headless --load "$CAM_SAVE" --fixed-dt 16 \
        --exec "cube 61" \
        --exec-at 15 "camtrace 1; behaviour 0; $cvars" \
        --exec-at 20 "teleport 11600 1500 17900 0" \
        --exec-at 60 "input up $walk" \
        "$@" --exit > "$work/$name.log" 2>&1 || fail "run $name failed: exit $?"
    cam_tsv "$work/user-$name/adeline.log" > "$work/$name.tsv"
}

# read_run <name> <question>
#   gap         the first row out of the box, the rows until the next box, and the rows from there on
#   moved       the largest change in the gap of the shown view from the row before it, as
#               "<yaw> <pitch> <distance> <look-at point>"
#   unlike <name>   rows of the gap on which that run showed another view, or stood elsewhere
#   back <row>  rows from <row> on that show the view of the row before the gap
read_run() {
    python3 - "$work" "$@" <<'PY'
import csv, math, sys
def table(name):
    return list(csv.DictReader(open("%s/%s.tsv" % (sys.argv[1], name)), delimiter="\t"))
rows, ask = table(sys.argv[2]), sys.argv[3:]
SHOWN = ("sbeta", "salpha", "sdist", "sx", "sy", "sz")
def shown(r): return [int(r[k]) for k in SHOWN]
def turn(a, b): return abs((a - b + 2048) % 4096 - 2048)
first = next((i for i in range(1, len(rows)) if rows[i - 1]["zone"] == "1" and rows[i]["zone"] == "0"), -1)
last = first
while 0 <= last < len(rows) and rows[last]["zone"] == "0":
    last += 1
if ask[0] == "gap":
    print(first, last - first, len(rows) - last)
elif first < 1:
    print("none")
elif ask[0] == "moved":
    was, now = shown(rows[first - 1]), [shown(r) for r in rows[first:last]]
    print(max(turn(v[0], was[0]) for v in now), max(abs(v[1] - was[1]) for v in now),
          max(abs(v[2] - was[2]) for v in now), int(max(math.dist(v[3:], was[3:]) for v in now)))
elif ask[0] == "unlike":
    other = table(ask[1])
    keys = SHOWN + ("hxw", "hzw", "zone")
    print(sum(1 for i in range(first, last) if i >= len(other) or any(rows[i][k] != other[i][k] for k in keys)))
elif ask[0] == "back":
    was = shown(rows[first - 1])
    print(sum(1 for r in rows[int(ask[1]):] if shown(r) == was))
PY
}

# --- Across the gap ------------------------------------------------------------------------------
trail_run classic "cam_follow 0" 120 --tick 220
trail_run auto "cam_follow 1" 120 --tick 220

for run in classic auto; do
    read -r first crossed after <<< "$(read_run "$run" gap)"
    [ "$first" -gt 0 ] && [ "$crossed" -ge 10 ] && [ "$after" -gt 0 ] \
        || fail "$run: the walk never left a shot's box for the next one's (row $first, $crossed rows, $after after): the route missed the gap"
done
[ "$(read_run classic moved)" = "0 0 0 0" ] \
    || fail "the classic camera moved in the gap by $(read_run classic moved) (yaw, pitch, distance, look-at): nothing to measure the Auto camera by"

moved="$(read_run auto moved)"
[ "$moved" = "0 0 0 0" ] \
    || fail "between two shots the Auto camera moved the view by $moved (yaw, pitch, distance, look-at) and back"
unlike="$(read_run auto unlike classic)"
[ "$unlike" = 0 ] \
    || fail "between two shots the Auto camera's view was not the classic camera's on $unlike of $crossed rows"

# --- Standing in it, and the player's own input ---------------------------------------------------
# Row 165 is tick 180: the trace begins at tick 15.
trail_run stand "cam_follow 1" 68 --tick 260
read -r first rows after <<< "$(read_run stand gap)"
[ "$first" -gt 0 ] && [ "$first" -lt 160 ] && [ "$after" = 0 ] \
    || fail "the hero did not stop in the gap (row $first, $rows rows, $after after)"
[ "$(read_run stand moved)" = "0 0 0 0" ] \
    || fail "the hero stood in the gap and the view left the shot by $(read_run stand moved)"

# An orbit, a tilt, the wheel and Center camera. From ten rows on no row shows the shot.
for input in "camnudge 20 0 5" "camnudge 0 5 5" "wheel 2" "key enter 3"; do
    trail_run took "cam_follow 1" 68 --exec-at 180 "$input" --tick 260
    [ "$(read_run took back 175)" = 0 ] \
        || fail "in the gap '$input' did not take the view from the shot: $(read_run took back 175) later rows still show it"
    [ "$(read_run took back "$first")" -ge 60 ] \
        || fail "'$input': the view had left the shot before the player asked for it"
done

# --- Where a dip ends --------------------------------------------------------------------------------
# away_run <name> <cube> <in a shot's box> <under one>: from the shot to that spot in one step.
away_run() {
    mkdir -p "$work/user-$1"
    LBA2_USER_DIR="$work/user-$1" ctl_headless --load "$CAM_SAVE" --fixed-dt 16 \
        --exec "cube $2" \
        --exec-at 15 "camtrace 1; cam_follow 1" \
        --exec-at 20 "teleport $3" \
        --exec-at 100 "teleport $4" \
        --tick 180 --exit > "$work/$1.log" 2>&1 || fail "run $1 failed: exit $?"
    cam_tsv "$work/user-$1/adeline.log" > "$work/$1.tsv"
    read -r first rows after <<< "$(read_run "$1" gap)"
    [ "$first" -gt 0 ] && [ "$after" = 0 ] \
        || fail "$1: the hero did not go from a shot's box to under it (row $first, $rows rows, $after after)"
}

# In cube 132 the ground beside a shot goes 223 under the floor of its box and on for thousands of
# units. A step into it is a dip; 3,700 units into it is not.
away_run near 132 "16448 1950 4672 1024" "17472 680 4416"
[ "$(read_run near moved)" = "0 0 0 0" ] \
    || fail "just under the shot's box, a step from it, the view left the shot by $(read_run near moved)"
away_run far 132 "16448 1950 4672 1024" "19904 680 3392"
[ "$(read_run far moved)" != "0 0 0 0" ] \
    || fail "3,700 units on under the shot's box the view is still the shot's"

# In cube 97 the bank under the end of the covered bridge is a place of its own, 545 under the
# floor of the bridge's shot and 800 from where that shot had him.
away_run bank 97 "16448 2000 15552 3072" "15680 900 15360"
[ "$(read_run bank moved)" != "0 0 0 0" ] \
    || fail "on the bank under the bridge the view is still the bridge's shot"

pass "between two shots the view stayed on the shot like the classic camera's, over $crossed rows"
