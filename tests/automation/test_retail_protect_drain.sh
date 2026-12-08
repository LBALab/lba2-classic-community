#!/usr/bin/env bash
# The Protective spell must end at the hero's last magic point, not run past it.
#
# GereExtras (EXTRA.CPP) takes the spell's magic with MagicPoint -= GetDeltaMove(...), then ends
# the spell at MagicPoint <= 0. MagicPoint is a U8: a drain larger than the points left wraps it
# round to near 255, the test never sees 0, and the spell goes on with far more magic than the
# level holds. In play the drain is 2 points a second, so an ordinary frame takes one point at
# most, and it wraps when something else took the last point first (a magic ball's throw costs
# one, as does LM_SUB_MAGIC_POINT, both stopping at 0), or over a frame long enough to drain two.
#
# Test: frames of 1.3 s (--fixed-dt 1300) make each step drain two or three points, which reach
# the same subtraction without a one-frame race: from the save's 20 points (magic level 1) a
# step meets 2 left and takes more. Cast the spell (C) and read the
# magic as it drains. With the fix on, it never goes over the level's maximum, and the spell
# has ended at 0 (NO_CHOC off). With it off, each way a player can (master No, Custom with the
# fix's own row off), it wraps over the maximum, the original's.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=retail_protect_drain
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Desert Island.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"
TICKS="25 30 40 60"
NO_CHOC=$((1 << 17))

drain() { # rules -> "<max> <magic at each of TICKS> <NO_CHOC at the last>"
    local rules="$1" dir t dumps=()
    dir="$(mktemp -d)"
    cp "$SAVE" "$dir/s.LBA"
    mkdir "$dir/user"
    for t in $TICKS; do
        dumps+=(--exec-at "$t" "dumpstate $(engine_path "$dir/d$t.json")")
    done
    # `give protection` grants the spell, `magic` fills the points; scancode 6 is C, the spell's key
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 1300 --exec "${rules}skipmodals 1; godmode 1" \
        --exec-at 10 "give protection; magic" --exec-at 20 "key 6 4 2" "${dumps[@]}" \
        --tick 70 --exit >/dev/null 2>&1
    python3 -c "
import json, sys
d = [json.load(open('%s/d%s.json' % (sys.argv[1], t))) for t in sys.argv[2].split()]
print(d[0]['inventory']['magic_level'] * 20, ' '.join(str(x['inventory']['magic_point']) for x in d),
      1 if d[-1]['hero']['flags'] & $NO_CHOC else 0)
" "$dir" "$TICKS" 2>/dev/null
    rm -rf "$dir"
}

fails=""
for arm in "on|" "master off|fix_retail 0; " "own row off|fix_retail 2; fix_protect_drain 0; "; do
    name="${arm%%|*}"
    rules="${arm#*|}"
    got="$(drain "$rules")"
    read -r max m25 m30 m40 m60 choc <<<"$got"
    if [ -z "${choc:-}" ] || [ "${m25:-99}" -ge "${max:-0}" ]; then
        fails="$fails
  fix $name: wanted the spell cast and draining, got '$got' (max, magic at ticks $TICKS, NO_CHOC)"
        continue
    fi
    over=0
    for m in "$m25" "$m30" "$m40" "$m60"; do [ "$m" -gt "$max" ] && over=1; done
    if [ "$name" = on ]; then
        [ "$over" = 0 ] && [ "$m60" = 0 ] && [ "$choc" = 0 ] || fails="$fails
  fix on: wanted the magic never over $max and the spell ended at 0, got '$got'"
    else
        [ "$over" = 1 ] || fails="$fails
  fix $name: wanted the original's wrap over $max, got '$got'"
    fi
done

[ -z "$fails" ] || fail "the Protective spell's drain:$fails"
pass "the Protective spell ends at the last point with the fix, wraps the magic round without it"
