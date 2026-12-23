#!/usr/bin/env bash
# The holomap bought at the White Leaf Desert bazaar must work, and stay sold.
#
# The 1997 data's script for the bazaar (scene 36, the hero's life script) sells the holomap on
# the stall (object 4) for 10 kashes: GIVE_GOLD_PIECES, KILL_OBJ 4, FOUND_OBJECT 0, and nothing
# more. Every other holomap in the game follows FOUND_OBJECT 0 with SET_VAR_GAME FLAG_HOLOMAP 1,
# the flag the holomap key needs. Without it the player has paid for a holomap that never
# opens, and the stall, which suicides once FLAG_HOLOMAP is 1, has it for sale again on the next
# visit. The fix sets the flag at that one FOUND_OBJECT (SOURCES/RETAILSCRIPT.CPP).
#
# Test: with FLAG_HOLOMAP cleared and kashes to spend, stand at the stall facing it, press
# Action, pick the shopkeeper's second answer ("OK by me!"), then walk back into the bazaar.
# Every arm must have paid the 10 kashes, so a purchase that never happened can't pass as the
# fix being off. With the fix on, FLAG_HOLOMAP is 1 and the stall is empty on the way back in;
# with it off, each way a player can (master No, Custom with the fix's own row off), the flag
# stays 0 and the holomap is on the stall again, the original's.
#
# The choice is a menu spinning in its own loop, so the pick is two `key` holds (Down, Enter)
# rather than `input`, armed to land after the menu opens; `skipmodals` gets the question and the
# found-object screen out of the way, and would answer the menu with its first row, "No".
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=retail_bazaar_holomap
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Desert Island.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"
STALL=4
STALL_BODY=30           # the holomap on the stall
AT="4776 256 4752 1024" # beside the stall, facing it: DISTANCE_MESSAGE 4 is 600, under the script's 750

stall_body() { # -> "<cube> <body of object 4>" in the bazaar, FLAG_HOLOMAP cleared, before anything is bought
    local dir
    dir="$(mktemp -d)"
    cp "$SAVE" "$dir/s.LBA"
    mkdir "$dir/user"
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 16 --exec "skipmodals 1" \
        --exec-at 5 "vargame 0 0; cube 36" --tick 60 --dump-state "$dir/state.json" --exit >/dev/null 2>&1
    jget "$dir/state.json" "'%d %d' % (d['scene']['cube'], d['actors'][$STALL]['body'])" 2>/dev/null
    rm -rf "$dir"
}

buy() { # rules -> "<kashes spent> <FLAG_HOLOMAP> <stall's life on the way back in>"
    local rules="$1" dir
    dir="$(mktemp -d)"
    cp "$SAVE" "$dir/s.LBA"
    mkdir "$dir/user"
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 16 --exec "${rules}skipmodals 1; godmode 1" \
        --exec-at 5 "vargame 0 0; cube 36" --exec-at 50 "gold" --exec-at 58 "dumpstate $(engine_path "$dir/before.json")" \
        --exec-at 60 "teleport $AT" --exec-at 64 "input search 3; key down 4 100; key enter 4 200" \
        --exec-at 160 "cube 36" --tick 220 --dump-state "$dir/after.json" --exit >/dev/null 2>&1
    python3 -c "
import json, sys
b = json.load(open(sys.argv[1])); a = json.load(open(sys.argv[2]))
print('%d %d %d' % (b['inventory']['gold'] - a['inventory']['gold'], a['vars']['nonzero'].get('0', 0), a['actors'][$STALL]['life']))
" "$dir/before.json" "$dir/after.json" 2>/dev/null
    rm -rf "$dir"
}

body="$(stall_body)"
[ "${body%% *}" = 36 ] || fail "did not reach the bazaar (got '$body')"
[ "$body" = "36 $STALL_BODY" ] || skip "this data's bazaar has no holomap on object $STALL (got body '${body#* }')"

fails=""
for arm in "on|" "master off|fix_retail 0; " "own row off|fix_retail 2; fix_bazaar_holomap 0; "; do
    name="${arm%%|*}"
    rules="${arm#*|}"
    got="$(buy "$rules")"
    read -r spent flag life <<<"$got"
    if [ "${spent:-}" != 10 ]; then
        fails="$fails
  fix $name: wanted the holomap bought for 10 kashes, got '$got' (kashes spent, FLAG_HOLOMAP, stall's life)"
        continue
    fi
    if [ "$name" = on ]; then
        [ "$flag" = 1 ] && [ "$life" = 0 ] || fails="$fails
  fix on: wanted FLAG_HOLOMAP 1 and the stall empty, got FLAG_HOLOMAP $flag and the stall's life $life"
    else
        [ "$flag" = 0 ] && [ "$life" != 0 ] || fails="$fails
  fix $name: wanted the original's FLAG_HOLOMAP 0 and the holomap back on the stall, got FLAG_HOLOMAP $flag and the stall's life $life"
    fi
done

[ -z "$fails" ] || fail "the bazaar's holomap:$fails"
pass "the bazaar's holomap sets FLAG_HOLOMAP and stays sold with the fix, neither without it"
