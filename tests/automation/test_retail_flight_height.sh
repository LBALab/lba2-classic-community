#!/usr/bin/env bash
# A clover leaf, a load and a kept scene must not move the height a bat flies at (#498).
#
# All three put a scene's objects back through InitLoadedObjs (OBJECT.CPP). The 1997 code does
# that on a clock that can be seconds later than the one the objects were left at: each one's
# animation frame counts as over, and the rest of its step is dropped with the position put back.
# A bat has no ground under it, so the height it bobs at is only the sum of its steps, and the
# part dropped shows as one jump up or down that stays until Twinsen leaves the scene. How big,
# up to 178, is a matter of where in its frame the bat was.
#
# Test: the way out of the Protective spell's cave (scene 183, bat object 21), by the lowest
# point of the bat's bob, over more than a whole bob (2.2 s) each time.
#   load:   the save has the bat's lowest point at 739; the original has it at 678 once loaded.
#   clover: Twinsen is put over the water at a tick where the original loses a whole frame's
#           step, drowns, and a clover brings him back; the original's bat comes down by 178.
#           Every arm must have spent one clover, so a run where he never drowned can't pass.
#   keep:   with scene_keep, he goes out by the upper door and in again; the original's rule
#           moves the bat by 32 to 122, by when he leaves. The scene must have been resumed.
# With the fix it is at 739 all through. The fix is switched off in lba2.cfg, each way a player
# can (master No, Custom with the fix's own row off), since --load is over before the first
# command runs.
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
SAVED=739  # the bat's lowest point, as the save has it
LOADED=678 # and as the original has it once loaded
STEP=-178  # where the original's clover leaves it from there

lows() { # clover|keep, lba2.cfg lines -> "<clovers spent | scenes resumed> <lowest Y before> <and after>"
    local what="$1" rules="$2" dir back
    local -a play
    dir="$(mktemp -d)"
    cp "$SAVE" "$dir/s.LBA"
    mkdir "$dir/user"
    printf '%b' "$rules" >"$dir/user/lba2.cfg"
    if [ "$what" = clover ]; then
        back='' # the clover's snapshot puts the clock back
        play=(--exec-at "$DROWN" "teleport 8000 768 23500" --tick $((DROWN + 400)))
    else
        back='resumed as it was left'
        play=(--exec-at 177 "teleport 9700 3840 800 2048" --exec-at 179 "input up 150"
            --exec-at 377 "teleport 8700 3840 22300 0" --exec-at 379 "input up 150" --tick 900)
    fi
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 16 \
        --exec "vargame $CLOVER 3; objtrace $BAT; cubetrace 1" "${play[@]}" \
        --dump-state "$dir/state.json" --exit >/dev/null 2>&1
    python3 -c "
import json, re, sys
spent = 3 - json.load(open(sys.argv[1]))['vars']['nonzero'].get('$CLOVER', 0)
mark, y, back, last, resumed, cube = sys.argv[3], [], 0, 0, 0, 183
for line in open(sys.argv[2], encoding='latin-1'):
    m = re.search(r'\[cube\] island \d+: \d+ -> (\d+)', line)
    if m:
        cube = int(m.group(1))
    if mark and mark in line:
        resumed, back = resumed + 1, len(y)
    m = re.search(r'\[obj\] t=(\d+) obj=$BAT pos=-?\d+,(-?\d+),', line)
    if m and cube == 183:
        if not mark and int(m.group(1)) < last:
            back = len(y)
        last = int(m.group(1))
        y.append(int(m.group(2)))
n = resumed if mark else spent
print(n, min(y[:back]), min(y[back:])) if min(back, len(y) - back) > 150 else print(n, 'too few steps')
" "$dir/state.json" "$dir/user/adeline.log" "$back" 2>/dev/null
    rm -rf "$dir"
}

fails=""
for arm in "on|" "master off|RetailFixes: 0\n" "own row off|RetailFixes: 2\nRetailFixFlightHeight: 0\n"; do
    name="${arm%%|*}"
    for what in clover keep; do
        rules="${arm#*|}"
        [ "$what" = clover ] || rules="${rules}SceneKeep: 1\nSceneKeepIndoors: 1\n"
        got="$(lows "$what" "$rules")"
        read -r n before after <<<"$got"
        case "$n $before $after" in
            1\ [0-9]*\ [0-9]*) ;;
            *)
                fails="$fails
  $what, fix $name: wanted one clover spent or one scene resumed, and the bat followed before and after, got '$got'"
                continue
                ;;
        esac
        if [ "$name" = on ]; then
            [ "$before $after" = "$SAVED $SAVED" ] || fails="$fails
  $what, fix on: the bat's lowest point was $before and then $after, want $SAVED"
            continue
        fi
        [ "$before" = "$LOADED" ] || fails="$fails
  load, fix $name: the bat's lowest point was $before, want the original's $LOADED"
        if [ "$what" = clover ]; then
            [ "$after" = $((LOADED + STEP)) ] || fails="$fails
  clover, fix $name: the bat's lowest point went from $before to $after, want $((LOADED + STEP))"
        else
            [ "$after" != "$before" ] || fails="$fails
  keep, fix $name: the bat stayed at $before, so this shows nothing"
        fi
    done
done

[ -z "$fails" ] || fail "the height a bat flies at:$fails"
pass "the bat's lowest point stays at $SAVED over a load, a clover leaf and a kept scene, and moves as in the original without the fix"
