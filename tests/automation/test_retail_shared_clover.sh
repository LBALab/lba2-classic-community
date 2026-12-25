#!/usr/bin/env bash
# The clover boxes in the hideout under Celebration and in Island CX's secret passage must each
# be had once (#751).
#
# In the 1997 data both scripts keep game variable 244: the hideout's (scene 129, object 6) is gone
# for good once it is 1, and the passage's (180, 16) gives a plain bonus instead of a clover leaf
# box once it is 1. So whichever is taken first, the other is lost. The fix moves the passage's
# reads and writes to 247, which nothing else uses (SOURCES/RETAILSCRIPT.CPP).
#
# Test: walk the hero onto the passage's box, the hideout's taken (244 at 1) and not (0), and read
# the clover boxes and both variables:
#   - fix on:  a clover box either way, 247 set, 244 left as it was;
#   - fix off: with 244 at 1 no clover box (the bonus), with 244 at 0 a clover box and 244 set:
#              the original's, each way a player can switch it off;
#   - 247 already set (the box taken with the fix on): no clover box, fix on or off -- once the
#     fix has written 247 the passage goes on reading it.
# A save from before the fix with 244 at 1 can't say which box set it: the fix takes it as the
# hideout's, so the "on, 244 at 1" row gives a clover box (right when it was the hideout's, a
# second one when it was the passage's -- fix_shared_clover's help says so).
#
# Then the switch in play: take the box, switch the fix, leave the cube and come back, walk onto
# it again. One clover box in all, but off-then-on: that is the save from before the fix (244 at 1,
# 247 at 0), so the passage gives its box a second time.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=retail_shared_clover
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Island CX.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"

passage_box() { # rules 244-before 247-before -> "<clover boxes gained> <244> <247>" after walking onto it
    local rules="$1" before="$2" before247="${3:-0}" dir
    dir="$(mktemp -d)"
    cp "$SAVE" "$dir/s.LBA"
    mkdir "$dir/user"
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 16 --exec "${rules}skipmodals 1; godmode 1" \
        --exec-at 5 "cube 180" --exec-at 59 "dumpstate $(engine_path "$dir/before.json")" --exec-at 60 "vargame 244 $before; vargame 247 $before247; teleport actor 16" \
        --exec-at 62 "input up 20" --tick 120 --dump-state "$dir/state.json" --exit >/dev/null 2>&1
    python3 -c "import json,sys
b=json.load(open(sys.argv[1])); d=json.load(open(sys.argv[2])); v=d['vars']['nonzero']
assert d['scene']['cube'] == 180
print(d['inventory']['clover_boxes'] - b['inventory']['clover_boxes'], v.get('244', 0), v.get('247', 0))" \
        "$dir/before.json" "$dir/state.json" 2>/dev/null
    rm -rf "$dir"
}

switched() { # first-rules second-rules -> "<clover boxes gained> <244> <247>" after taking it, switching, coming back
    local dir
    dir="$(mktemp -d)"
    cp "$SAVE" "$dir/s.LBA"
    mkdir "$dir/user"
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 16 --exec "${1}skipmodals 1; godmode 1"         --exec-at 5 "cube 180" --exec-at 59 "dumpstate $(engine_path "$dir/before.json")" --exec-at 60 "vargame 244 0; vargame 247 0; teleport actor 16"         --exec-at 62 "input up 20" --exec-at 125 "${2}cube 180" --exec-at 180 "teleport actor 16" --exec-at 182 "input up 20"         --tick 240 --dump-state "$dir/state.json" --exit >/dev/null 2>&1
    python3 -c "import json,sys
b=json.load(open(sys.argv[1])); d=json.load(open(sys.argv[2])); v=d['vars']['nonzero']
assert d['scene']['cube'] == 180
print(d['inventory']['clover_boxes'] - b['inventory']['clover_boxes'], v.get('244', 0), v.get('247', 0))"         "$dir/before.json" "$dir/state.json" 2>/dev/null
    rm -rf "$dir"
}

fails=""
check() { # name rules 244-before 247-before wanted
    local got
    got="$(passage_box "$2" "$3" "$4")"
    [ "$got" = "$5" ] || fails="$fails
  fix $1, 244 at $3, 247 at $4: wanted '$5' (clover boxes gained, 244, 247), got '$got'"
}
check "on" "" 1 0 "1 1 1"
check "on" "" 0 0 "1 0 1"
check "on" "" 0 1 "0 0 1"
check "master off" "fix_retail 0; " 1 0 "0 1 0"
check "master off" "fix_retail 0; " 0 0 "1 1 0"
check "master off" "fix_retail 0; " 0 1 "0 0 1"
check "own row off" "fix_retail 2; fix_shared_clover 0; " 1 0 "0 1 0"
check "own row off" "fix_retail 2; fix_shared_clover 0; " 0 0 "1 1 0"
check "own row off" "fix_retail 2; fix_shared_clover 0; " 0 1 "0 0 1"

twice() { # name first-rules second-rules wanted
    local got
    got="$(switched "$2" "$3")"
    [ "$got" = "$4" ] || fails="$fails
  $1: wanted '$4' (clover boxes gained, 244, 247), got '$got'"
}
twice "fix on throughout" "" "" "1 0 1"
twice "fix off throughout" "fix_retail 0; " "fix_retail 0; " "1 1 0"
twice "fix on, then off" "" "fix_retail 0; " "1 0 1"
twice "fix off, then on (a save from before the fix)" "fix_retail 0; " "fix_retail 1; " "2 1 1"

[ -z "$fails" ] || fail "the passage's clover box:$fails"
pass "the passage's box keeps its own flag with the fix, shares the hideout's without it"
