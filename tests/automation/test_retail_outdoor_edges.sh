#!/usr/bin/env bash
# Every edge between two outdoor scenes, walked across once each way: the right scene, no step but his own (#707).
#
# With fix_outdoor_crossing Twinsen stands where the original never lets him, in the outer half
# brick of an outdoor scene, and it finds the edges that lead somewhere by the game's own
# change-of-scene zones. So every one of them outdoors is walked, there being one for each
# direction: 110 of the 112 over the 47 scenes that have any, 95 at a Sporty run and 15 over
# water, gas or lava with the protopack. The two left out can't be reached on foot or in the air:
# 42 to 43 at its north end and 60 to 61 have scenery along the whole edge. The rolling demo's own
# copies of the scenes (195 and up) are left out too, as a script holds him there.
#
# Wanted of each: one scene change, to the scene the zone names; from the last place he had in the
# old scene to the first in the new one, no more than one step of his along (49 units at 16 ms), no
# more than his sway to the side, and no more than the slope of the ground up or down; and then on
# into the new scene, more than 200 units in, so he is neither sent back nor stuck at the edge.
#
# The places come from the ground of both scenes, sampled along every edge: free of walls and
# scenery on both sides. test_retail_outdoor_crossing.sh has the fix off, and the edges that lead
# nowhere.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: big
TESTNAME=retail_outdoor_edges
. "$(dirname "$0")/lib.sh"
precheck

SAVES="$REPO/tests/savegame/corpus/saves/steam_classic_2023"
for save in "The End almost" Anon1; do
    [ -f "$SAVES/$save.LBA" ] || skip "no corpus save: $SAVES/$save.LBA"
done

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

# from to x y z beta: 640 units from the edge, facing it
tr ',' '\n' >"$tmp/walk" <<'EOF'
42 49 13952 280 32128 0, 42 48 15744 280 640 2048
42 43 640 280 19392 3072, 42 43 640 280 27136 3072, 42 49 28224 280 32128 0
42 48 1984 2530 640 2048, 43 42 32128 780 19456 1024, 43 46 31616 530 32128 0
43 42 32128 530 27136 1024, 45 47 32128 5655 12096 1024, 46 49 32128 30 10560 1024
46 43 31616 530 640 2048, 47 48 12096 4530 32128 0, 47 45 640 5655 12096 3072
47 50 32128 6905 13952 1024, 48 42 2624 2530 32128 0, 48 47 12096 4530 640 2048
49 42 14016 280 640 2048, 49 46 640 530 1024 3072, 49 42 28224 280 640 2048
49 46 640 155 12032 3072, 50 47 640 6905 13952 3072, 55 56 12928 30 32128 0
55 60 32128 2070 29952 1024, 56 55 12928 30 640 2048, 56 57 29120 880 32128 0
56 61 32128 3600 7808 1024, 57 56 29120 880 640 2048, 57 58 17280 1135 32128 0
57 62 32128 1815 15104 1024, 58 57 17280 1135 640 2048, 58 63 32128 30 13184 1024
59 60 6912 200 32128 0, 59 64 32128 285 29824 1024, 60 59 6912 200 640 2048
60 55 640 2070 29952 3072, 60 65 32128 1135 18752 1024, 61 62 19904 2495 32128 0
61 56 640 3600 7808 3072, 61 66 32128 200 19392 1024, 62 61 19904 2495 640 2048
62 63 3904 1082 32128 0, 62 57 640 1815 15104 3072, 62 67 32128 1220 28480 1024
63 62 3904 1082 640 2048, 63 58 640 30 13184 3072, 63 68 32128 30 13952 1024
64 65 8960 795 32128 0, 64 59 640 285 29824 3072, 64 69 32128 795 22528 1024
65 64 8960 795 640 2048, 65 66 10304 200 32128 0, 65 60 640 1135 18624 3072
65 70 32128 200 12288 1024, 66 65 10304 285 640 2048, 66 67 19968 200 32128 0
66 61 640 200 19392 3072, 66 71 32128 30 17472 1024, 67 66 19968 200 640 2048
67 68 9792 30 32128 0, 67 62 640 1220 28480 3072, 67 72 32128 30 28928 1024
68 67 9792 30 640 2048, 68 63 640 30 15296 3072, 69 70 4096 30 32128 0, 69 64 640 795 22528 3072
70 69 4096 30 640 2048, 70 71 15552 200 32128 0, 70 65 640 200 12288 3072
71 70 15552 200 640 2048, 71 72 18560 52 32128 0, 71 66 640 30 17472 3072
72 71 18560 30 640 2048, 72 67 640 30 28928 3072, 75 77 32128 355 13120 1024
77 75 640 355 13120 3072, 87 138 9152 1592 32128 0, 87 89 32128 7630 8384 1024
88 89 2880 7843 32128 0, 89 88 2944 8756 640 2048, 89 87 640 7630 8448 3072
90 138 640 3330 17664 3072, 96 97 26112 1480 32128 0, 97 96 26112 1480 640 2048
97 99 32128 3098 20928 1024, 98 99 15552 2030 32128 0, 99 98 15552 2030 640 2048
99 97 640 3230 20928 3072, 108 109 29056 149 32128 0, 109 108 29056 130 640 2048
131 132 26624 3880 32128 0, 132 131 26624 3868 640 2048, 138 87 9152 1592 640 2048
138 90 32128 3280 17664 1024
EOF
tr ',' '\n' >"$tmp/fly" <<'EOF'
68 73 32128 0 16384 1024, 72 73 17280 0 32128 0, 73 72 17280 0 640 2048, 73 68 640 0 16384 3072
89 90 32384 0 32128 0, 90 92 32128 0 17920 1024, 92 90 640 0 17920 3072
96 98 32128 0 13888 1024, 98 96 640 0 13888 3072, 102 105 31744 0 32128 0
103 105 32128 0 17600 1024, 105 102 31744 0 640 2048, 105 103 640 0 17600 3072
130 131 32128 0 31744 1024
EOF

# Two that the last chapters shut, one by a barricade in 48 and one by a script in 90: from a save of
# the first.
echo "42 48 10432 280 640 2048" >"$tmp/walk1"
echo "90 89 32384 0 640 2048" >"$tmp/fly1"

# The legs one after the other in one run, objtrace off from the end of one to the start of the
# next. Over water he has to be flying from the first tick there, so the key is held throughout.
for kind in walk walk1; do
    while read -r from to x y z beta; do
        printf 'objtrace off\nbehaviour 1\ncube %s\nwait 3\nteleport %s %s %s %s\nwait 2\nobjtrace 0\ninput up 40\nwait 48\n' \
            "$from" "$x" "$y" "$z" "$beta"
    done <"$tmp/$kind" >"$tmp/$kind.cfg"
done
for kind in fly fly1; do
    while read -r from to x y z beta; do
        printf 'objtrace off\nbehaviour 4\ninput up 130\ncube %s\nwait 1\nteleport %s %s %s %s\nwait 5\nobjtrace 0\nwait 95\n' \
            "$from" "$x" "$y" "$z" "$beta"
    done <"$tmp/$kind" >"$tmp/$kind.cfg"
done

read_legs() { # legs, trace -> a line for each leg that went wrong
    python3 - "$1" "$2" <<'EOF'
import re, sys

legs = [tuple(map(int, l.split())) for l in open(sys.argv[1]) if l.strip()]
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
    print('%d of %d legs in the trace' % (len(runs), len(legs)))
for (a, b, x0, _, z0, beta), run in zip(legs, runs):
    name = '%d to %d at %d,%d' % (a, b, x0, z0)
    dx, dz = {0: (0, 1), 1024: (1, 0), 2048: (0, -1), 3072: (-1, 0)}[beta]
    crossed = [i for i in range(1, len(run)) if run[i][0] != run[i - 1][0]]
    if run[0][0] != a or [run[i][0] for i in crossed] != [b]:
        print('%s: went through %s, last at %s' % (name, [run[0][0]] + [run[i][0] for i in crossed], run[-1][1:]))
        continue
    p, q, end = run[crossed[0] - 1], run[crossed[0]], run[-1]
    x, z = q[1] + 32768 * dx - p[1], q[3] + 32768 * dz - p[3]
    along, side, up = x * dx + z * dz, x * dz + z * dx, q[2] - p[2]
    into = (end[1] - q[1]) * dx + (end[3] - q[3]) * dz
    if not 0 <= along <= 49 or abs(side) > 30 or abs(up) > 49:
        print('%s: one step of %d along, %d to the side and %d up' % (name, along, side, up))
    if into < 200:
        print('%s: got %d into the scene' % (name, into))
EOF
}

export LBA2_TEST_TIMEOUT="${LBA2_TEST_TIMEOUT:-90}"
fails=""
total=0
for kind in walk fly walk1 fly1; do
    n="$(grep -c '[0-9]' "$tmp/$kind")"
    total=$((total + n))
    ticks=$((n * 60 + 20))
    first="behaviour 1"
    save="$SAVES/The End almost.LBA"
    case "$kind" in fly*) ticks=$((n * 103 + 20)); first="vargame 21 1; behaviour 4; input up 130" ;; esac
    case "$kind" in *1) save="$SAVES/Anon1.LBA" ;; esac
    mkdir "$tmp/$kind.user"
    cp "$save" "$tmp/$kind.LBA"
    LBA2_USER_DIR="$tmp/$kind.user" ctl_headless --load "$tmp/$kind.LBA" --fixed-dt 16 \
        --exec "skipmodals 1; godmode 1; cubetrace 1; $first" --exec-file "$(engine_path "$tmp/$kind.cfg")" \
        --tick "$ticks" --exit >/dev/null 2>&1 || fails="$fails
  the run of the ${kind} legs did not end well"
    bad="$(read_legs "$tmp/$kind" "$tmp/$kind.user/adeline.log")"
    [ -z "$bad" ] || fails="$fails
  ${bad//$'\n'/$'\n'  }"
done

[ -z "$fails" ] || fail "the edges between outdoor scenes:$fails"
pass "$total edges crossed at his own pace, each into the scene its zone names"
