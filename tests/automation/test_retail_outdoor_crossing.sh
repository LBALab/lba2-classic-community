#!/usr/bin/env bash
# Walking over the edge between two outdoor scenes must not move Twinsen a brick in one frame (#707).
#
# The original holds him half a brick (256 units) inside an outdoor scene's edge, and the
# change-of-scene zone there puts him half a brick inside the next scene: 512 units, one brick, in
# one step. On some edges the zone also moves him to the side, 512 units between scenes 64 and 65.
# With fix_outdoor_crossing he walks up to the edge, and the step that goes past it ends in the next
# scene where it would have ended in the world (DoAnimExt, EXTFUNC.CPP; GereZoneChangeCube,
# OBJECT.CPP; SCENE_EDGE.H).
#
# Test 1, eight edges on three islands, both ways east-west and north-south, at a Sporty run. The
# positions are the world's: the next scene's are carried on from this one's.
#   on: from the last place he had in the old scene to the first in the new one is no more than one
#     running step along (49 units at 16 ms), and no more than the run's own sway to the side.
#   off, each way a player can (master No, Custom with the fix's own row off): 512 units, the
#     original's.
# Test 2, an edge with no scene over it (75, west): held where the original holds him and drowned in
#   the empty water, scene 94, at the same place with the fix on and off.
# Test 3, a save made in the outer half brick, where the original never stands: loaded with the fix
#   on, he is where he was saved and stays in that scene.
#
# Every edge of the game is walked by test_retail_outdoor_edges.sh.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=retail_outdoor_crossing
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/The End almost.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

# from to x y z beta: 640 units from the edge, facing it
cat >"$tmp/legs" <<'EOF'
42 49 13952 280 32128 0
49 42 14016 280 640 2048
43 42 32128 780 19456 1024
42 43 640 280 27136 3072
64 65 8960 795 32128 0
65 64 8960 795 640 2048
97 99 32128 3030 20928 1024
99 97 640 3230 20928 3072
EOF

run() { # out-file, save, args...: one headless run, its trace in out-file
    local out="$1" save="$2" dir
    shift 2
    dir="$(mktemp -d)"
    cp "$save" "$dir/s.LBA"
    mkdir "$dir/user"
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 16 "$@" --exit >/dev/null 2>&1
    cp "$dir/user/adeline.log" "$out" 2>/dev/null
    [ -z "${KEEP:-}" ] || cp "$dir/user/save/bugs/$KEEP.lba" "$tmp/$KEEP.LBA" 2>/dev/null
    rm -rf "$dir"
}

# The legs one after the other in one run, objtrace off from the end of one to the start of the next.
while read -r from to x y z beta; do
    printf 'objtrace off\nbehaviour 1\ncube %s\nwait 3\nteleport %s %s %s %s\nwait 2\nobjtrace 0\ninput up 34\nwait 38\n' \
        "$from" "$x" "$y" "$z" "$beta"
done <"$tmp/legs" >"$tmp/legs.cfg"

fails=""
for arm in "on|" "master off|fix_retail 0; " "own row off|fix_retail 2; fix_outdoor_crossing 0; "; do
    IFS='|' read -r name rules <<<"$arm"
    run "$tmp/trace" "$SAVE" --exec "${rules}skipmodals 1; godmode 1; cubetrace 1" \
        --exec-file "$(engine_path "$tmp/legs.cfg")" --tick 370
    bad="$(python3 - "$tmp/legs" "$tmp/trace" "$name" <<'EOF'
import re, sys

legs = [tuple(map(int, l.split())) for l in open(sys.argv[1])]
runs, cube, last = [], None, None
for line in open(sys.argv[2], encoding='latin-1'):
    m = re.search(r'\[cube\] island -?\d+: -?\d+ -> (\d+)', line)
    if m:
        cube = int(m.group(1))
    m = re.search(r'\[obj\] t=(\d+) obj=0 pos=(-?\d+),(-?\d+),(-?\d+) ', line)
    if m:
        t, x, y, z = map(int, m.groups())
        if last is None or t - last > 40:
            runs.append([])  # the trace was off: the next leg
        last = t
        runs[-1].append((cube, x, y, z))
if len(runs) != len(legs):
    sys.exit(print('%d of %d legs in the trace' % (len(runs), len(legs))))
for (a, b, _, _, _, beta), run in zip(legs, runs):
    dx, dz = {0: (0, 1), 1024: (1, 0), 2048: (0, -1), 3072: (-1, 0)}[beta]
    crossed = [i for i in range(1, len(run)) if run[i][0] != run[i - 1][0]]
    if run[0][0] != a or [run[i][0] for i in crossed] != [b]:
        print('%d to %d: went through %s' % (a, b, [run[0][0]] + [run[i][0] for i in crossed]))
        continue
    p, q = run[crossed[0] - 1], run[crossed[0]]
    x, z = q[1] + 32768 * dx - p[1], q[3] + 32768 * dz - p[3]
    along, side = x * dx + z * dz, x * dz + z * dx
    if sys.argv[3] == 'on':
        ok, want = 0 <= along <= 49 and abs(side) <= 30, 'a running step, 0 to 49 along'
    else:
        ok, want = along == 512, "the original's 512 along"
    if not ok:
        print('%d to %d: wanted %s, got %d along and %d to the side' % (a, b, want, along, side))
EOF
)"
    [ -z "$bad" ] || fails="$fails
  fix $name: ${bad//$'\n'/$'\n'  fix $name: }"

    # Test 2: the first place he has in the empty water
    run "$tmp/trace" "$SAVE" --exec "${rules}skipmodals 1; godmode 1; cubetrace 1; behaviour 1; cube 75" \
        --exec-at 8 "teleport 640 30 17024 3072" --exec-at 12 "objtrace 0; input up 40" --tick 60
    at="$(sed -n '/\[cube\] island .*: 75 -> 94/,$ s/.*obj=0 pos=\([-0-9,]*\) .*/\1/p' "$tmp/trace" | head -1)"
    [ "$name" != on ] || water="$at"
    [ -n "$at" ] && [ "$at" = "$water" ] || fails="$fails
  fix $name: walking off 75 with no scene over the edge, wanted him in 94 at '$water', got '$at'"
done

# Test 3: stop him in the outer half brick of 42's south edge, save, load
KEEP=edge run "$tmp/trace" "$SAVE" --exec "skipmodals 1; godmode 1; behaviour 0; cube 42" \
    --exec-at 8 "teleport 13952 280 32400 0" --exec-at 14 "input up 30" --exec-at 60 "objtrace 0; savebug edge" --tick 65
was="$(sed -n 's/.*obj=0 pos=\([-0-9,]*\) .*/\1/p' "$tmp/trace" | tail -1)"
if [ ! -f "$tmp/edge.LBA" ] || [ "${was##*,}" -le 32512 ]; then
    fails="$fails
  no save made past the original's margin (z 32512) in 42: he was at '$was'"
else
    run "$tmp/trace" "$tmp/edge.LBA" --exec "cubetrace 1; objtrace 0" --tick 40
    now="$(sed -n 's/.*obj=0 pos=\([-0-9,]*\) .*/\1/p' "$tmp/trace" | tail -1)"
    if [ "$now" != "$was" ] || grep -q '\[cube\] island .*: 42 -> ' "$tmp/trace"; then
        fails="$fails
  a save made at $was in 42: wanted him there once loaded, got '$now' $(grep -o '\[cube\] island.*' "$tmp/trace" | tail -1)"
    fi
fi

[ -z "$fails" ] || fail "the edge between two outdoor scenes:$fails"
pass "he walks over the edge at his own pace, and a brick in one step without the fix"
