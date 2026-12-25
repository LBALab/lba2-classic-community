#!/usr/bin/env bash
# Twinsen says his line about the Desert Island's sea cave off Moya's back as well as on it (#928).
#
# Moya carries him into the cave (scene 113). His life script has a line for the first Action near
# her: text 337, "I didn't know about this cave.", while she carries him, and text 327 once he has
# got off. The Desert's texts have no 327 in any language, so nothing is shown, and the script
# marks the line said all the same. The fix has that one MESSAGE say 337 (SOURCES/RETAILSCRIPT.CPP).
#
# Test: he comes in as the bay outside sends him (game variable 143 at 1, then scene 113), rides to
# the quay, turns, jumps off, steps back to the edge and presses Action, all by input. With the fix
# on, a dialogue is on screen; with it off, each way a player can (master No, Custom with the fix's
# own row off), there is none: the original's. Either way the script reached its line (the text it
# named, and cube variable 4 set after it), and a second Action says nothing more. On her back the
# line is 337 with the fix on or off.
#
# Enter closes the dialogue where there is one, and only recentres the view where there is none, so
# every arm presses the same keys.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=retail_cave_line
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Desert Island.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"

RIDING="wait 300; behaviour 0"
ASHORE="behaviour 1; wait 1000; input right 40; wait 45; input action 4; wait 145; behaviour 0; input down 42; wait 100"

cave() { # rules where -> "<carried> <texts named> <on screen after each Action> <cube variable 4>"
    local rules="$1" where="$2" dir
    dir="$(mktemp -d)"
    cp "$SAVE" "$dir/s.LBA"
    mkdir "$dir/user"
    printf '%s\n' "${rules}wait 5; vargame 143 1; cube 113; $where; dumpstate $(engine_path "$dir/before.json"); lifetrace 0" \
        "input action 4; wait 200 polls; onscreen; key enter 2; wait 20" \
        "input action 4; wait 200 polls; onscreen; dumpstate $(engine_path "$dir/after.json"); wait 2; exit" >"$dir/walk.cfg"
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 16 --exec-file "$(engine_path "$dir/walk.cfg")" \
        --tick 2000 --exit >"$dir/out" 2>/dev/null
    python3 -c "
import json, re, sys
b = json.load(open(sys.argv[1])); a = json.load(open(sys.argv[2])); out = open(sys.argv[3], errors='replace').read()
assert b['scene']['cube'] == 113 and a['scene']['cube'] == 113
print(b['vars']['nonzero'].get('143', 0), ','.join(re.findall(r'\[life\] obj=0 MESSAGE dial=(\d+)', out)),
      ','.join(re.findall(r'onscreen: (\w+)', out)), a['vars_cube']['nonzero'].get('4', 0))
" "$dir/before.json" "$dir/after.json" "$dir/out" 2>/dev/null
    rm -rf "$dir"
}

fails=""
check() { # name rules where wanted
    local got
    got="$(cave "$2" "$3")"
    [ "$got" = "$4" ] || fails="$fails
  $1: wanted '$4' (on her back, texts named, on screen after each Action, cube variable 4), got '$got'"
}
check "off her back, fix on" "" "$ASHORE" "0 337 dialog,play 1"
check "off her back, master off" "fix_retail 0; " "$ASHORE" "0 327 play,play 1"
check "off her back, own row off" "fix_retail 2; fix_cave_line 0; " "$ASHORE" "0 327 play,play 1"
check "on her back, fix on" "" "$RIDING" "1 337 dialog,play 1"
check "on her back, master off" "fix_retail 0; " "$RIDING" "1 337 dialog,play 1"

[ -z "$fails" ] || fail "Twinsen's line in the sea cave:$fails"
pass "Twinsen says his line about the cave on Moya's back and off it with the fix, on it only without"
