#!/usr/bin/env bash
# Outdoors, Twinsen must slide past the corners of decor and along cliffs, not catch on them (#745).
#
# Decor is boxes. DoCornerReajustDecors (EXTFUNC.CPP) keeps his box out of them by asking which
# half of the step, its X or its Z, runs into one, and puts that half back. Two gaps, both in the
# 1997 code: a step that meets a box exactly at its corner has no such half, so it goes through and
# he walks on inside the box, up to his middle; and it tries two boxes a frame, which on top of a
# fence are the piece he stands on and the next, so beside a tree he stops where they join.
# A cliff is ground he may not walk, and DoCornerReajustExtPt slides him along its edge. It puts a
# step into the next square of ground back to that square's side, and where the edge crosses the
# squares at a slant that can be forbidden ground too, so he stops, on a straight edge as well.
#
# Test: the Hacienda, four walks by held keys, each pushing sideways.
#   tree:  past the corner of the fenced tree's box, then along its side;
#   sign:  past the corner of the signpost's box, then along its side;
#   joint: along the top of the fence, over a joint between two pieces, the tree beside him;
#   cliff: along a rock face, straight, past four corners of the ground's squares.
# With the fix, his box stays out of the tree and the sign, and he gets past the joint and the rock.
# With it off, each way a player can (master No, Custom with the fix's own row off), he ends half
# inside the tree and the sign, and stands still at the joint and at the rock.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=retail_outdoor_corner
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Hacienda.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

# Each walk: name, where he starts, his facing (0 is +z, 1024 is +x), frames Up is held.
WALKS=(
    "tree 22782 250 1780 3762 100"
    "sign 18166 250 4111 2420 100"
    "joint 20575 1195 2600 465 80"
    "cliff 23314 1125 8975 178 240"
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
check() { # name, wanted (slides|catches), what walks printed
    local problems
    problems="$(python3 -c "
import sys
want, got = sys.argv[1], {}
for line in sys.argv[2].split('\n'):
    if line:
        name, x, y, z = line.split()
        got[name] = int(x), int(y), int(z)
bad = []
# The faces that look to +x, and where along them in z; his box reaches 250 to each side.
for name, face, z0, z1 in ('tree', 22433, 2204, 3807), ('sign', 17772, 2444, 3632):
    if name not in got:
        bad.append('the walk past the %s did not run' % name)
        continue
    x, y, z = got[name]
    if not z0 < z < z1:
        bad.append('past the %s he ends at %d,%d,%d, not beside it' % (name, x, y, z))
    elif want == 'slides' and x - 250 <= face:
        bad.append('he ends %d units inside the %s' % (face - (x - 250), name))
    elif want == 'catches' and x - 250 > face:
        bad.append('he ends clear of the %s: the original lets him into it' % name)
if 'joint' not in got:
    bad.append('the walk over the joint did not run')
else:
    x, y, z = got['joint']
    if y != 1195:
        bad.append('over the joint he ends at %d,%d,%d, off the fence' % (x, y, z))
    elif want == 'slides' and z < 3400:
        bad.append('he stops at the joint, at z %d' % z)
    elif want == 'catches' and z > 2950:
        bad.append('he gets past the joint, to z %d: the original stops him' % z)
if 'cliff' not in got:
    bad.append('the walk along the rock did not run')
else:
    x, y, z = got['cliff']
    if want == 'slides' and z < 10500:
        bad.append('he stops at the rock, at %d,%d,%d' % (x, y, z))
    elif want == 'catches' and z > 9800:
        bad.append('he gets past the rock, to %d,%d,%d: the original stops him' % (x, y, z))
print('; '.join(bad))
" "$2" "$3" 2>&1)"
    [ -z "$problems" ] || fails="$fails
  $1: $problems"
}

check "fix on" slides "$(walks "")"
check "master off" catches "$(walks "fix_retail 0; ")"
check "own row off" catches "$(walks "fix_retail 2; fix_outdoor_corner 0; ")"

[ -z "$fails" ] || fail "past outdoor corners:$fails"
pass "Twinsen slides past the corners of outdoor decor and along cliffs, and catches on them without the fix"
