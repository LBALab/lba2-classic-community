#!/usr/bin/env bash
# Lock-on (#851): with lock_on 1, holding lock_on_key takes the nearest enemy in front of Twinsen,
# and he keeps turning to it while the player moves him. LOCKON.H has the rules, tests/lock_on the
# ones that need no game.
#
# 1. A crab on the beach of Citadel Island (scene 49, object 5) that circles as it fights. Left, held
#    for 9.6 s, takes him round it, more than one full turn, with the crab never more than 60 degrees
#    off his heading. He turns at the 1280 units a second the scripts' MOVE_FOLLOW has, so a crab at
#    his feet gets ahead of him by some 40. With the lock off the same keys turn him on the spot, a
#    full turn off the crab.
# 2. His punches turn with the crab until it dies. The lock goes with it, its key still down, and
#    his heading stays where it was.
# 3. Who can be taken: anyone whose armour is below the 51 no blow gets through, 1000 units in front
#    of him each. Mr. Paul on the harbour (scene 43, object 4) never is, in three seconds of the key
#    held. The Zeelichian there who reads his newspaper until he is hit (object 16) is, and so is a
#    guard (scene 104, object 6) the scene has at 51 and his script, by then, at 5.
#    So are those with 51 whose scripts ask whether Twinsen hit them: Felix on the harbour (object
#    2), the child on the pharmacy's roof (scene 48, object 5) and the kindergarten's teacher (scene
#    37, object 3). An arrow of the Temple of Bu's rails (scene 10, object 4) asks too, but it is a
#    thing: the console does not even count it.
#    Punched, Felix goes to jump into the water, and his script no longer asks: the lock lets go of
#    him, its key still down.
# 4. His own penguin, always object 1: before it is out the key takes Felix, 3300 units off; then
#    the penguin, which is nearer, and he can blow it up, here with the sabre, before it does so by
#    itself after five seconds. The lock goes with it, and the next one out can be taken at once.
# 5. With lock_on_toggle 1 a press locks him on the crab and he keeps to it with the key up, as far
#    round it as in 1. The next press lets go, and nothing but a press takes it again.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise.
# Tier: medium
TESTNAME=lock_on
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Desert Island.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"
Q=20 # SDL scancode of the lock's key here; none is set by default

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
cp "$SAVE" "$tmp/s.LBA"
mkdir "$tmp/user"

# Runs the console script on stdin, one dump each ten ticks from <from> on: $tmp/<name>/<tick>.json.
play() { # play <name> <from> <ticks>
    local name="$1" from="$2" ticks="$3"
    mkdir "$tmp/$name"
    python3 -c "
import sys
dumps, start, ticks = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
lines = [(int(t), c) for t, c in (l.strip().split(' ', 1) for l in sys.stdin if l.strip())]
lines += [(t, 'dumpstate %s/%04d.json' % (dumps, t)) for t in range(start, ticks - 5, 10)]
now = 0
for t, c in sorted(lines, key=lambda l: l[0]):
    if t > now:
        print('wait %d' % (t - now))
        now = t
    print(c)
" "$(engine_path "$tmp/$name")" "$from" "$ticks" | tr -d '\r' >"$tmp/user/$name.cfg"
    LBA2_USER_DIR="$tmp/user" ctl_headless --load "$tmp/s.LBA" --fixed-dt 16 --exec "exec $name" \
        --tick "$ticks" --exit >"$tmp/$name.txt" 2>&1 || fail "$name: engine exit $?"
}

# The targets the `lockon` command gave, in order.
targets() { sed -n 's/.*lockon: .*, target \(-\{0,1\}[0-9]*\).*/\1/p' "$tmp/$1.txt" | tr -d '\r' | tr '\n' ' '; }

# "<how far round object <obj> he went, of 4096> <the most it was off his heading> <how far it moved>"
round() { # round <name> <obj>
    python3 -c "
import glob, json, math, sys
bearing = went = worst = 0
seen = []
for f in sorted(glob.glob(sys.argv[1] + '/*.json')):
    d = json.load(open(f))
    h, o = d['hero'], [a for a in d['actors'] if a['index'] == int(sys.argv[2])][0]
    to = int(round(math.atan2(o['x'] - h['x'], o['z'] - h['z']) * 2048 / math.pi))
    if seen:
        went += (to - bearing + 2048) % 4096 - 2048
    bearing = to
    worst = max(worst, abs((h['beta'] - to + 2048) % 4096 - 2048))
    seen.append((o['x'], o['z']))
print(abs(went), worst, int(max(math.dist(seen[0], p) for p in seen)))
" "$(engine_path "$tmp/$1")" "$2" | tr -d '\r'
}

# --- 1. round a crab, with the lock and without ----------------------------------------
crab="1 lock_on_key $Q; skipmodals 1; cube 49
3 godmode 1
31 teleport 19200 0 20900 800"

circle() { # circle <name> <lock_on>
    play "$1" 240 840 <<END
$crab
2 lock_on $2
100 key $Q 740
225 lockon
230 key left 600
830 lockon
END
}
circle round 1
got="$(targets round)"
[ -n "$got" ] || fail "the engine has no lock-on: $(grep -am1 'lock_on' "$tmp/round.txt" | tr -d '\r')"
[ "$got" = "5 5 " ] || fail "wanted the crab (object 5) locked at ticks 225 and 830, got '$got'"
read -r went worst moved <<<"$(round round 5)"
[ "${went:-0}" -ge 4096 ] || fail "wanted him to go round the crab, went $went of 4096"
[ "${worst:-4096}" -le 683 ] || fail "wanted him turned to the crab, it was up to $worst of 4096 off"
[ "${moved:-0}" -ge 100 ] || fail "the crab never moved ($moved), so this shows little"

circle off 0
[ "$(targets off)" = "-1 -1 " ] || fail "with lock_on 0 the key locked: '$(targets off)'"
read -r _ spun _ <<<"$(round off 5)"
[ "${spun:-0}" -ge 1024 ] || fail "with lock_on 0 Left kept him turned to the crab (at most $spun off)"

# --- 2. to its death ----------------------------------------------------------------------
play kill 240 700 <<END
$crab
2 lock_on 1
100 key $Q 590
225 lockon
230 behaviour 2; key space 400
680 lockon
END
got="$(targets kill)"
[ "$got" = "5 -1 " ] || fail "wanted the crab locked at tick 225 and nothing at 680, got '$got'"
read -r died moved_after <<<"$(python3 -c "
import glob, json, sys
at, beta = None, []
for f in sorted(glob.glob(sys.argv[1] + '/*.json')):
    d = json.load(open(f))
    if at is None and [a for a in d['actors'] if a['index'] == 5 and a['life'] <= 0]:
        at = d['tick']
    if at is not None:
        beta.append(d['hero']['beta'])
print(at or 0, max(beta) - min(beta) if beta else -1)
" "$(engine_path "$tmp/kill")" | tr -d '\r')"
[ "${died:-0}" -gt 0 ] || fail "the crab never died"
[ "$moved_after" = 0 ] || fail "his heading moved by $moved_after after the crab died at tick $died"

# --- 3. who can be taken --------------------------------------------------------------------
who() { # who <name> <scene> <object> <teleport in front of it> <its armour> <target wanted> [<command>]
    play "$1" 200 260 <<END
1 lock_on 1; lock_on_key $Q; skipmodals 1; ${7:+$7; }cube $2
31 teleport $4
60 key $Q 190
240 lockon
END
    read -r armour away moves <<<"$(python3 -c "
import json, math, sys
d = json.load(open(sys.argv[1]))
h, o = d['hero'], [a for a in d['actors'] if a['index'] == int(sys.argv[2])][0]
print(o['armure'], int(math.hypot(o['x'] - h['x'], o['z'] - h['z'])), h['move'])
" "$(engine_path "$tmp/$1/0200.json")" "$3" | tr -d '\r')"
    [ "$armour" = "$5" ] || fail "$1 (scene $2, object $3): wanted armour $5, it has $armour"
    [ "$away" -le 1200 ] && [ "$moves" = 1 ] || fail "$1 is $away away and his move is $moves, so this shows little"
    got="$(targets "$1")"
    [ "$got" = "$6 " ] || fail "$1 (scene $2, object $3, armour $5): wanted target $6, got '$got'"
}
who paul 43 4 "9175 750 18612 0" 51 -1
who felix 43 2 "22464 768 16504 2048" 51 2
who roof 48 5 "11300 2000 19234 3072" 51 5
who teacher 37 3 "2000 512 2816 3072" 51 3 "vargame 253 1"
who reader 43 16 "22016 750 10008 2048" 11 16
who guard 104 6 "12800 2560 17704 2048" 5 6 "vargame 69 2"

play arrow 200 260 <<END
1 lock_on 1; skipmodals 1; cube 10
240 lockon
END
arrow="$(python3 -c "
import json, sys
print(*[a['life'] > 0 and a['body'] >= 0 for a in json.load(open(sys.argv[1]))['actors'] if a['index'] == 4])
" "$(engine_path "$tmp/arrow/0240.json")" | tr -d '\r')"
[ "$arrow" = True ] || fail "the temple's arrow (scene 10, object 4) is not there, so this shows little"
if grep -aq "lockon: obj 4," "$tmp/arrow.txt"; then fail "an arrow of the temple's rails counts as one to lock on"; fi

play dive 200 460 <<END
1 lock_on 1; lock_on_key $Q; skipmodals 1; cube 43
31 teleport 22464 768 15904 2048
60 key $Q 390
200 lockon
210 behaviour 2; key space 100
440 lockon
END
got="$(targets dive)"
[ "$got" = "2 -1 " ] || fail "wanted Felix locked until he is hit, got '$got'"

# --- 4. the penguin -------------------------------------------------------------------------
play penguin 100 420 <<END
1 lock_on 1; lock_on_key $Q; skipmodals 1; cube 43
31 teleport 19607 760 13818 300
40 give penguin 5; give sword; behaviour 2; weapon 10; magic
60 key $Q 20
70 lockon
100 key n 4
110 key $Q 260; input throw 255
130 lockon
375 lockon; key n 4
385 key $Q 30
400 lockon
END
got="$(targets penguin)"
[ "$got" = "2 1 -1 1 " ] || fail "wanted the penguin (object 1) locked while it is out and no longer, got '$got'"
blown="$(python3 -c "
import json, sys
print(*[[a['life'] for a in json.load(open('%s/%s.json' % (sys.argv[1], t)))['actors'] if a['index'] == 1][0]
        for t in ('0140', '0370')])
" "$(engine_path "$tmp/penguin")" | tr -d '\r')"
read -r before after <<<"$blown"
[ "$before" -gt 0 ] && [ "$after" = 0 ] || fail "the sabre did not blow the penguin up: its life went from $before to $after"

# --- 5. pressed, not held --------------------------------------------------------------------
play toggle 240 960 <<END
$crab
2 lock_on 1; lock_on_toggle 1
100 key $Q 10
225 lockon
230 key left 600
830 lockon
840 key $Q 10
860 lockon
925 lockon
930 key $Q 10
945 lockon
END
got="$(targets toggle)"
[ "$got" = "5 5 -1 -1 5 " ] || fail "with lock_on_toggle wanted the crab locked until the second press and from the third, got '$got'"
rm "$tmp/toggle"/08[4-9]*.json "$tmp/toggle"/09*.json
read -r toggled off_it _ <<<"$(round toggle 5)"
[ "${toggled:-0}" -ge 4096 ] && [ "${off_it:-4096}" -le 683 ] \
    || fail "with the key up he went $toggled of 4096 round the crab and was up to $off_it off it"

pass "$went of 4096 round the crab and at most $worst off it; anyone below armour 51 can be taken, the penguin too, and those who answer a hit; with lock_on_toggle $toggled round it on one press"
