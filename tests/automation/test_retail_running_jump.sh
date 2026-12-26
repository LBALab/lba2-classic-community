#!/usr/bin/env bash
# A Sporty run carried into another scene, or on from a loaded save, must still give a running jump (#746).
#
# A jump pressed in a Sporty run takes off from the foot the run is on, LEFT_JUMP or RIGHT_JUMP
# in WorkFlags; with neither, it is the jump from a stand, two thirds as long. The run sets a foot
# at three of its frames. A scene change carries the run over at the frame it was on, but through
# InitAnim, which clears the foot: until the next of those frames, up to 0.4 s later, the original
# gives the jump from a stand. A load clears the foot the same way, and a save has no Jumping,
# which DoDir (OBJECT.CPP) arms only at the run's first frame: in a run that goes on through a load
# made from the title, or from a stand, every jump is the one from a stand until he stops.
#
# Test: three runs by held keys.
#   edge: from scene 42 north into 49, the jump pressed 0.1 s after the crossing;
#   door: from 42 into the house of interior 3, the same;
#   load: a save made 1.2 s into a run in 49, Up held through the load, the jump pressed 0.6 s in.
# With the fix, each gives a running jump, left foot (25) or right (26); with it off, each way a
# player can (master No, Custom with the fix's own row off), the jump from a stand (14). Then the
# edge with the fix on but a short run-up, the crossing 0.4 s into the run: a jump from a stand, as
# without a scene change, so no more than the run's own speed is carried over. Every run must make
# its jump in the scene named, within the frames named of getting there.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=retail_running_jump
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

# One run of the engine, with a jump pressed at a tick -> "<scene> <frames he ran there> <gen_anim>".
# The frames are those from the last scene change, or from the load, to the jump. The rules go in
# lba2.cfg, since --load is over before the first command runs.
jump() { # save, press tick, lba2.cfg lines, first commands, harness args...
    local save="$1" press="$2" rules="$3" first="$4" dir="$tmp/run"
    shift 4
    rm -rf "$dir"
    mkdir -p "$dir/user"
    cp "$save" "$dir/s.LBA"
    printf '%b' "$rules" >"$dir/user/lba2.cfg"
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 16 \
        --exec "${first}skipmodals 1; godmode 1; cubetrace 1; objtrace 0" "$@" \
        --exec-at "$press" "key space 2" --tick $((press + 20)) --dump-state "$dir/state.json" --exit >/dev/null 2>&1
    python3 -c "
import json, re, sys
ran, jumped = 0, False
for line in open(sys.argv[2], encoding='latin-1'):
    if '[cube] island' in line:
        ran, jumped = 0, False
    m = re.search(r'\[obj\] .* anim=(\d+) ', line)
    if m and not jumped:
        if m.group(1) == '67':  # the Sporty run
            ran += 1
        elif ran:
            jumped = True
state = json.load(open(sys.argv[1]))
print(state['scene']['cube'], ran, state['hero']['gen_anim'])
" "$dir/state.json" "$dir/user/adeline.log" 2>/dev/null
}

# The runs: the scene to jump in, and the frames he may have run there before the jump.
EDGE=(--exec-at 10 "behaviour 1; teleport 12000 250 28825 0" --exec-at 20 "key up 600")
SHORT=(--exec-at 10 "behaviour 1; teleport 12000 250 32100 0" --exec-at 20 "key up 600")
DOOR=(--exec-at 10 "behaviour 1; teleport 17852 250 10500 2048" --exec-at 20 "key up 600")

mkdir -p "$tmp/made"
cp "$SAVE" "$tmp/made/s.LBA"
LBA2_USER_DIR="$tmp/made" ctl_headless --load "$tmp/made/s.LBA" --fixed-dt 16 --exec "skipmodals 1; godmode 1; cube 49" \
    --exec-at 10 "behaviour 1; teleport 12000 250 600 0" --exec-at 20 "key up 600" --exec-at 95 "savebug running" \
    --tick 96 --exit >/dev/null 2>&1
RUNNING="$tmp/made/save/bugs/running.lba"
[ -f "$RUNNING" ] || fail "no save made in the run"

fails=""
check() { # name, wanted jump (run|stand), scene, frames from, to, the run's "<scene> <frames> <gen_anim>"
    local name="$1" want="$2" scene="$3" from="$4" to="$5" got="$6" in ran anim kind
    read -r in ran anim <<<"$got"
    case "${anim:-}" in
        25 | 26) kind=run ;;
        14) kind=stand ;;
        *) kind="nothing" ;;
    esac
    if [ "${in:-}" != "$scene" ] || [ "${ran:-0}" -lt "$from" ] || [ "$ran" -gt "$to" ]; then
        fails="$fails
  $name: wanted the jump in scene $scene after $from to $to frames there, got '$got' (scene, frames, anim)"
    elif [ "$kind" != "$want" ]; then
        fails="$fails
  $name: wanted the jump from a $want, got one from a $kind (anim $anim)"
    fi
}

for arm in "on|run|" "master off|stand|RetailFixes: 0\n" "own row off|stand|RetailFixes: 2\nRetailFixRunningJump: 0\n"; do
    IFS='|' read -r name want rules <<<"$arm"
    check "edge, fix $name" "$want" 49 1 12 "$(jump "$SAVE" 123 "$rules" "" "${EDGE[@]}")"
    check "door, fix $name" "$want" 3 1 12 "$(jump "$SAVE" 110 "$rules" "" "${DOOR[@]}")"
    check "load, fix $name" "$want" 49 30 40 "$(jump "$RUNNING" 37 "$rules" "key up 600; ")"
done
check "edge, short run-up, fix on" stand 49 1 12 "$(jump "$SAVE" 48 "" "" "${SHORT[@]}")"

[ -z "$fails" ] || fail "the jump out of a run carried over:$fails"
pass "a run carried over a scene's edge, through a door or on from a save gives a running jump, and the jump from a stand without the fix"
