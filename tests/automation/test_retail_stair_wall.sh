#!/usr/bin/env bash
# Between an indoor stairway and the wall, Twinsen must slide along the wall as on the stairs' other side (#818).
#
# Walking onto the stairs from the floor beside their top step, he comes closer to the wall than his
# box is wide: its corners are in the wall, and only the test of his middle still holds him. In the
# original that test slides him along a wall over empty cells only, and a stairway's are slopes
# (DoAnim, OBJECT.CPP), so in there he stays where he is unless he faces almost flush along the wall.
#
# Test: Twinsen's house, the stairs down from the upper floor. Walk him in from the floor at the top
# by held keys: he must end up in the strip, with the fix and without. Then walk down and up the
# stairs 44 degrees off flush, pushing into the wall: in the strip, and the mirror image on the open
# side, where his box is clear of its wall. The fix is on: as far in the strip as on the open side.
# It is off, each way a player can (master No, Custom with the fix's own row off): under a third of
# that. At the end of each walk his feet must be at the stairs' height.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=retail_stair_wall
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Kidnapped!.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

# The stairs: cells x 21 and 22, the wall's faces at 10752 and 11776, one step a cell up towards -z.
# Each walk: name, where he starts, his facing (0 is +z, 2048 is -z), frames Up is held.
WALKS=(
    "in 10480 2048 5900 1024 40"
    "strip-down 10852 1650 6400 3596 60"
    "open-down 11425 1650 6400 500 60"
    "strip-up 10852 1650 6400 2548 60"
    "open-up 11425 1650 6400 1548 60"
)

# One engine run through every walk -> a line each: "<name> <x> <y> <z>", where he ended up.
walks() { # rules
    local dir="$tmp/run" tick=20 w name x y z beta held
    local -a at=()
    rm -rf "$dir"
    mkdir -p "$dir/user"
    cp "$SAVE" "$dir/s.LBA"
    for w in "${WALKS[@]}"; do
        read -r name x y z beta held <<<"$w"
        at+=(--exec-at "$tick" "teleport $x $y $z $beta" --exec-at $((tick + 4)) "input up $held"
            --exec-at $((tick + held + 12)) "dumpstate $(engine_path "$dir/$name.json")")
        tick=$((tick + held + 20))
    done
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 16 \
        --exec "${1}skipmodals 1; godmode 1; behaviour 0" "${at[@]}" --tick "$tick" --exit >/dev/null 2>&1
    for w in "${WALKS[@]}"; do
        name="${w%% *}"
        python3 -c "import json,sys
h = json.load(open(sys.argv[2]))['hero']
print(sys.argv[1], h['x'], h['y'], h['z'])" "$name" "$dir/$name.json" 2>/dev/null
    done
}

fails=""
check() { # name, wanted (slides|sticks), what walks printed
    local problems
    problems="$(python3 -c "
import sys
want, got = sys.argv[1], {}
for line in sys.argv[2].split('\n'):
    if line:
        name, x, y, z = line.split()
        got[name] = int(x), int(y), int(z)
bad = []
if len(got) != 5:
    bad.append('only %d of the 5 walks ran' % len(got))
else:
    x, y, z = got['in']
    if not (10752 <= x < 10752 + 250 and y < 2048):
        bad.append('walked onto the stairs from the floor, he is at %d,%d,%d, not in the strip' % (x, y, z))
    for way, sign in ('down', 1), ('up', -1):
        strip, stairs = (sign * (got[side + way][2] - 6400) for side in ('strip-', 'open-'))
        if stairs < 400:
            bad.append('%s the open side he went %d units only' % (way, stairs))
        if want == 'slides' and abs(strip - stairs) > 20:
            bad.append('%s the strip he went %d units, on the open side %d' % (way, strip, stairs))
        if want == 'sticks' and strip * 3 > stairs:
            bad.append('%s the strip he went %d units, on the open side %d: the original holds him' % (way, strip, stairs))
        for side in 'strip-', 'open-':
            x, y, z = got[side + way]
            if abs(y - (1664 - (z - 6400) / 2)) > 4:
                bad.append('%s%s he ends at %d,%d,%d, off the stairs' % (side, way, x, y, z))
print('; '.join(bad))
" "$2" "$3" 2>&1)"
    [ -z "$problems" ] || fails="$fails
  $1: $problems"
}

check "fix on" slides "$(walks "")"
check "master off" sticks "$(walks "fix_retail 0; ")"
check "own row off" sticks "$(walks "fix_retail 2; fix_stair_wall 0; ")"

[ -z "$fails" ] || fail "along the wall beside a stairway:$fails"
pass "between a stairway and the wall Twinsen slides along it as on the open side, and sticks without the fix"
