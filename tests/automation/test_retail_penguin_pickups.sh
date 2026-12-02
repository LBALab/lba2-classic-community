#!/usr/bin/env bash
# Three Meca-Penguins found lying about must add one to the count, not set it to one (#749).
#
# The 1997 data's life scripts for the penguin in the Temple of Bu (scene 10, object 43),
# backstage at Otringal's bar (134, 12) and in the Emperor's room on Island CX (181, 21) take
# the item and then SET_VAR_GAME FLAG_MECA_PINGOUIN 1, where every other penguin pickup adds
# one: a player carrying three is left with one. The fix overrides that one instruction
# (SOURCES/RETAILSCRIPT.CPP).
#
# Test: in each scene, with three penguins carried, walk the hero onto the penguin and read
# the count. With the fix on it is 4; with it off, each way a player can (master No, Custom
# with the fix's own row off), it is 1, the original's.
#
# Not every release has all three. The US CD (Activision) has no penguin backstage at the bar:
# scene 134 holds a different object list, and object 12 has no body; the fix leaves it alone
# there (its row's bytes don't match). Each pickup names the body its penguin wears and whether a
# release may lack it: only 134 may, and is then left out with a note. A penguin missing anywhere
# else fails.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=retail_penguin_pickups
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Island CX.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"
PICKUPS=("10 43 25 0" "134 12 69 1" "181 21 69 0") # scene, object, the penguin's body, may be absent

body_of() { # scene obj -> the body object obj wears in scene, before anything is walked
    local dir
    dir="$(mktemp -d)"
    cp "$SAVE" "$dir/s.LBA"
    mkdir "$dir/user"
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 16 --exec "skipmodals 1" \
        --exec-at 5 "cube $1" --tick 60 --dump-state "$dir/state.json" --exit >/dev/null 2>&1
    jget "$dir/state.json" "'%d %d' % (d['scene']['cube'], d['actors'][$2]['body'] if $2 < len(d['actors']) else -1)" 2>/dev/null
    rm -rf "$dir"
}

penguins_after() { # rules scene obj -> the count after walking onto the penguin with 3 carried
    local rules="$1" scene="$2" obj="$3" dir
    dir="$(mktemp -d)"
    cp "$SAVE" "$dir/s.LBA"
    mkdir "$dir/user"
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 16 --exec "${rules}skipmodals 1; godmode 1" \
        --exec-at 5 "cube $scene" --exec-at 60 "vargame 14 3; teleport actor $obj" --exec-at 62 "input up 20" \
        --tick 160 --dump-state "$dir/state.json" --exit >/dev/null 2>&1
    jget "$dir/state.json" "'%d %d' % (d['scene']['cube'], d['vars']['nonzero'].get('14', 0))" 2>/dev/null
    rm -rf "$dir"
}

fails=""
tested=0
absent=""
for pickup in "${PICKUPS[@]}"; do
    set -- $pickup
    body="$(body_of "$1" "$2")"
    if [ "$body" != "$1 $3" ]; then
        if [ "${body%% *}" != "$1" ]; then
            fails="$fails
  scene $1: did not reach it (got '$body')"
        elif [ "$4" != 1 ]; then
            fails="$fails
  scene $1 object $2: wanted the penguin's body $3, got '${body#* }'"
        else
            absent="$absent $1"
        fi
        continue
    fi
    tested=$((tested + 1))
    for arm in "on|" "master off|fix_retail 0; " "own row off|fix_retail 2; fix_penguin_pickups 0; "; do
        name="${arm%%|*}"
        rules="${arm#*|}"
        want=4
        [ "$name" = "on" ] || want=1
        got="$(penguins_after "$rules" "$1" "$2")"
        [ "$got" = "$1 $want" ] || fails="$fails
  scene $1 object $2, fix $name: wanted scene $1 with $want penguins, got '$got'"
    done
done

[ -z "$fails" ] || fail "penguin counts:$fails"
if [ -n "$absent" ]; then
    pass "the pickups add one with the fix, set one without it (no penguin in this data in scene$absent)"
else
    pass "the three pickups add one with the fix, set one without it"
fi
