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
#              the original's, each way a player can switch it off.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=retail_shared_clover
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Island CX.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"

passage_box() { # rules 244-before -> "<clover boxes gained> <244> <247>" after walking onto it
    local rules="$1" before="$2" dir
    dir="$(mktemp -d)"
    cp "$SAVE" "$dir/s.LBA"
    mkdir "$dir/user"
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 16 --exec "${rules}skipmodals 1; godmode 1" \
        --exec-at 5 "cube 180" --exec-at 59 "dumpstate $(engine_path "$dir/before.json")" --exec-at 60 "vargame 244 $before; vargame 247 0; teleport actor 16" \
        --exec-at 62 "input up 20" --tick 120 --dump-state "$dir/state.json" --exit >/dev/null 2>&1
    python3 -c "import json,sys
b=json.load(open(sys.argv[1])); d=json.load(open(sys.argv[2])); v=d['vars']['nonzero']
assert d['scene']['cube'] == 180
print(d['inventory']['clover_boxes'] - b['inventory']['clover_boxes'], v.get('244', 0), v.get('247', 0))" \
        "$dir/before.json" "$dir/state.json" 2>/dev/null
    rm -rf "$dir"
}

fails=""
check() { # name rules 244-before wanted
    local got
    got="$(passage_box "$2" "$3")"
    [ "$got" = "$4" ] || fails="$fails
  fix $1, 244 at $3: wanted '$4' (clover boxes gained, 244, 247), got '$got'"
}
check "on" "" 1 "1 1 1"
check "on" "" 0 "1 0 1"
check "master off" "fix_retail 0; " 1 "0 1 0"
check "master off" "fix_retail 0; " 0 "1 1 0"
check "own row off" "fix_retail 2; fix_shared_clover 0; " 1 "0 1 0"
check "own row off" "fix_retail 2; fix_shared_clover 0; " 0 "1 1 0"

[ -z "$fails" ] || fail "the passage's clover box:$fails"
pass "the passage's box keeps its own flag with the fix, shares the hideout's without it"
