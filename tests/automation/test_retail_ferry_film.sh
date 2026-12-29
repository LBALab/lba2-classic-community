#!/usr/bin/env bash
# The ferry's second film must be picked again once one has been shown (#1056).
#
# After BOAT2 the hero's script picks one film more by game variable 108: at 0 it draws one of
# three and sets the variable to 1, 2 or 3; at 1 to 6 it plays one that was not shown last and
# moves the variable on. In scenes 197 and 200, the attract reel's copies of 43 and 60, the
# cases 1 to 6 have a one-byte value under a SWITCH that reads two, so none of them matches: no
# second film, and the variable stays as it is. The fix reads their one byte
# (SOURCES/RETAILSCRIPT.CPP).
#
# Test: scene 200, entered as the ferry leaves it for the Citadel (game variable 59 at 7), with
# the variable at each of 0 to 6. It plays its films and goes on to scene 43. At 0 there are two
# films with the fix or without. At 1 to 6 there are two and the variable moves to a value it may
# have next with the fix on; there is one and the variable stays with it off, each way a player
# can have it off (master No, Custom with the fix's own row off).
#
# The reel passes scene 200 without coming to the choice, and scene 197's own script never gets
# to it, so 197's six cases have the host test alone (tests/settings/test_retail_script.cpp).
#
# Local-only: needs retail data + a build; skips cleanly otherwise.
# Tier: medium
TESTNAME=retail_ferry_film
. "$(dirname "$0")/lib.sh"
precheck

DIR="$(mktemp -d)"
trap 'rm -rf "$DIR"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces
NEXT=("1 2 3" "4 5" "4 6" "5 6" "3" "2" "1") # variable 108 after the choice, by its value before

# crossings <rules, one command to a line> -> seven lines, one for each value before:
# "<films> <variable 108>", the second read once the ferry is across
crossings() {
    local value
    {
        printf 'wait 5\n%sskipmodals 1\n' "$1"
        for value in 0 1 2 3 4 5 6; do
            # Across in 502 ticks. The variable is printed as it is set and again as it is read.
            printf 'vargame 157 0\nvargame 59 7\nvargame 108 %d\ncube 200\nwait 540\nvargame 108\n' "$value"
        done
    } >"$DIR/crossings.cfg"
    mkdir -p "$DIR/user"
    LBA2_USER_DIR="$DIR/user" ctl_headless --fixed-dt 16 --verbose \
        --exec-file "$(engine_path "$DIR/crossings.cfg")" --tick 3850 --exit >"$DIR/out" 2>&1 ||
        fail "the engine failed: $(tail -2 "$DIR/out")"
    paste -d' ' \
        <(tr -d '\r' <"$DIR/out" | awk '/modal: PlayAcf .BOAT2/ { if (n) print n; n = 0 } /modal: PlayAcf/ { n++ } END { print n }') \
        <(tr -d '\r' <"$DIR/out" | sed -n 's/.*vargame\[108\] = //p' | awk 'NR % 2 == 0')
}

fails=""
for arm in "on|" "master off|fix_retail 0"$'\n' "own row off|fix_retail 2"$'\n'"fix_ferry_film 0"$'\n'; do
    name="${arm%%|*}"
    before=0
    while read -r films after; do
        if [ "$name" = on ] || [ "$before" = 0 ]; then
            films_want=2 want="${NEXT[$before]}"
        else
            films_want=1 want="$before"
        fi
        if [ "$films" != "$films_want" ] || [[ " $want " != *" ${after:-none} "* ]]; then
            fails="$fails
  fix $name, variable $before: wanted $films_want film(s) and ${want// / or } after them, got ${films:-none} and ${after:-none}"
        fi
        before=$((before + 1))
    done < <(crossings "${arm#*|}")
    [ "$before" = 7 ] || fails="$fails
  fix $name: $before crossings of 7"
done

[ -z "$fails" ] || fail "the ferry's second film:$fails"
pass "scene 200 picks the ferry's second film at every value of its variable with the fix, only at 0 without it"
