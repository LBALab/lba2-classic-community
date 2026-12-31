#!/usr/bin/env bash
# A clover leaf must not move the height a bat flies at (#498).
#
# A clover leaf puts the scene back from the snapshot taken where Twinsen last stood safely
# (RestartValidePos). The 1997 code does that on the clock of his death, seconds later than the
# snapshot: each object's animation frame counts as over, and the rest of its step is dropped
# with the position InitLoadedObjs puts back. A bat has no ground under it, so the height it bobs
# at is only the sum of its steps, and the part dropped shows as one jump up or down that stays
# until Twinsen leaves the scene. How big, up to 178, is a matter of when the snapshot was taken.
#
# Test: the way out of the Protective spell's cave (scene 183, bat object 21). Twinsen is put
# over the water at a tick where the original loses a whole frame's step, drowns, and a clover
# brings him back. The lowest point of the bat's bob is compared before and after, over more than
# a whole bob (2.2 s) each. Every arm must have spent one clover, so a run where he never drowned
# can't pass. With the fix the lowest point stays put; with it off, each way a player can (master
# No, Custom with the fix's own row off), it comes down by 178.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=retail_flight_height
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Protection Spell.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"
BAT=21
CLOVER=251 # FLAG_CLOVER
DROWN=210  # the tick he is put over the water
STEP=-178  # where the original leaves the bat then

lows() { # rules -> "<clovers spent> <bat's lowest Y before> <and after>"
    local rules="$1" dir
    dir="$(mktemp -d)"
    cp "$SAVE" "$dir/s.LBA"
    mkdir "$dir/user"
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 16 \
        --exec "${rules}vargame $CLOVER 3; objtrace $BAT" --exec-at $DROWN "teleport 8000 768 23500" \
        --tick $((DROWN + 400)) --dump-state "$dir/state.json" --exit >/dev/null 2>&1
    python3 -c "
import json, re, sys
spent = 3 - json.load(open(sys.argv[1]))['vars']['nonzero'].get('$CLOVER', 0)
y, back, last = [], 0, 0
for line in open(sys.argv[2], encoding='latin-1'):
    m = re.search(r'\[obj\] t=(\d+) obj=$BAT pos=-?\d+,(-?\d+),', line)
    if m:
        if int(m.group(1)) < last:
            back = len(y)  # the clover's snapshot puts the clock back
        last = int(m.group(1))
        y.append(int(m.group(2)))
print(spent, min(y[:back]), min(y[back:])) if min(back, len(y) - back) > 150 else print(spent, 'too few steps')
" "$dir/state.json" "$dir/user/adeline.log" 2>/dev/null
    rm -rf "$dir"
}

fails=""
for arm in "on|" "master off|fix_retail 0; " "own row off|fix_retail 2; fix_flight_height 0; "; do
    name="${arm%%|*}"
    got="$(lows "${arm#*|}")"
    read -r spent before after <<<"$got"
    case "$spent $before $after" in
        1\ [0-9]*\ [0-9]*) ;;
        *)
            fails="$fails
  fix $name: wanted one clover spent and the bat followed before and after it, got '$got'"
            continue
            ;;
    esac
    want=$before
    [ "$name" = on ] || want=$((before + STEP))
    [ "$after" = "$want" ] || fails="$fails
  fix $name: the bat's lowest point went from $before to $after, want $want"
done

[ -z "$fails" ] || fail "the bat's height over a clover leaf:$fails"
pass "the bat flies as high after a clover leaf as before it, and ${STEP#-} lower without the fix"
