#!/usr/bin/env bash
# The weapon wheel (#369): its button held, a stick or the arrows point at a weapon and letting go
# takes it; the mouse wheel takes the next or the previous one. WEAPON_WHEEL.H has the rules,
# tests/weapon_wheel the ones that need no game.
#
# On a save with all seven weapons, each switch is read back as the weapon and the behaviour of a
# state dump (the horn is a behaviour):
#   - the stick takes each of the seven, two arrows do, and nothing pointed at takes nothing;
#   - a weapon he does not own is not taken, by the button or by the mouse wheel;
#   - the mouse wheel goes round both ways, and on its way over the horn leaves his behaviour alone;
#   - outdoors with the Auto camera the mouse wheel is the camera's, except while the wheel is up;
#   - with weapon_wheel 0, the default, the same input switches nothing;
#   - a recording of all of it replays, its mouse wheel too, whose notches the recorder has as keys.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise.
# Tier: medium
TESTNAME=weapon_wheel
. "$(dirname "$0")/lib.sh"
precheck

SAVES="$REPO/tests/savegame/corpus/saves/steam_classic_2023"
INDOORS="$SAVES/The End almost.LBA" # every weapon, the sabre in his hand
OUTDOORS="$SAVES/Desert Island.LBA"
[ -f "$INDOORS" ] && [ -f "$OUTDOORS" ] || skip "no corpus saves in $SAVES"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

# The weapons in the order of their keys, as the dump numbers them, and where the stick points at each.
BALL=1 DARTS=2 BLOWTRON=23 HORN=22 GLOVE=11 PISTOL=9 SABRE=10
AT_BALL="0 -30000" AT_DARTS="23466 -18691" AT_BLOWTRON="29238 6679" AT_HORN="13007 27041"
AT_GLOVE="-13007 27041" AT_PISTOL="-29238 6679" AT_SABRE="-23466 -18691"
KEY=20      # Q, for the wheel's button; none is set by default
NORMAL=0 ATHLETIC=1 PLAYS=6 # behaviours; the last is the horn's

# Each step is some input and, 40 ticks later, what he should have: "weapon behaviour". The wheel
# takes no ticks while it is up, so a step's input is over by then.
n=0 script="" wanted=""
start() { n=0 script="$1" wanted=""; }
step() { # step <weapon> <behaviour> <what it shows> <command>...
    local want="$1 $2" what="$3" c
    shift 3
    n=$((n + 1))
    wanted="$wanted$n|$want|$what
"
    for c in "$@"; do
        script="$script
$c"
    done
    script="$script
wait 40
dumpstate $(engine_path "$tmp")/$n.json"
}

run() { # run <save> <extra engine args>... : the steps so far, in a user directory of its own
    local save="$1"
    shift
    rm -rf "$tmp/user" "$tmp"/*.json
    mkdir "$tmp/user"
    printf 'wait 2\n%s\n' "$script" >"$tmp/user/steps.cfg"
    LBA2_USER_DIR="$tmp/user" ctl_headless --load "$save" --fixed-dt 16 --exec "exec steps" \
        --tick $((n * 40 + 60)) "$@" --exit >"$tmp/out.txt" 2>&1 || fail "engine exit $?"
}

check() { # check <name> : each step's dump against what was wanted
    local fails
    fails="$(printf '%s' "$wanted" | python3 -c '
import json, sys
for line in sys.stdin:
    n, want, what = line.strip().split("|")
    try:
        hero = json.load(open("%s/%s.json" % (sys.argv[1], n)))["hero"]
        got = "%d %d" % (hero["weapon"], hero["behaviour"])
    except (OSError, ValueError, KeyError) as e:
        got = "no dump (%s)" % e
    if got != want:
        print("  %s: wanted weapon and behaviour %s, got %s" % (what, want, got))
' "$(engine_path "$tmp")" | tr -d '\r')"
    [ -z "$fails" ] || fail "$1:
$fails
$(grep -aE 'nknown command|\[ERROR\]' "$tmp/out.txt" | head -3)"
}

hold="key $KEY 30"

indoors() { # what is done indoors, with the wheel on or off
    start "skipmodals 1
weapon_wheel $1
weapon_wheel_key $KEY
wait 20"
    step $SABRE $NORMAL "the button alone" "$hold"
    step $BALL $NORMAL "the stick up" "$hold" "stick $AT_BALL 20"
    step $DARTS $NORMAL "the stick at the darts" "$hold" "stick $AT_DARTS 20"
    step $BLOWTRON $NORMAL "the stick at the Blowtron" "$hold" "stick $AT_BLOWTRON 20"
    step $GLOVE $NORMAL "the stick at the glove" "$hold" "stick $AT_GLOVE 20"
    step $PISTOL $NORMAL "the stick at the pistol" "$hold" "stick $AT_PISTOL 20"
    step $SABRE $NORMAL "the stick at the sabre" "$hold" "stick $AT_SABRE 20"
    step $HORN $PLAYS "the stick at the horn" "$hold" "stick $AT_HORN 20"
    step $HORN $PLAYS "the stick at the horn he has out" "$hold" "stick $AT_HORN 20"
    step $DARTS $NORMAL "Up and Right" "$hold" "key up 20 3" "key right 20 3"
    step $BALL $NORMAL "the mouse wheel up" "wheel 1"
    step $SABRE $NORMAL "the mouse wheel up from the first" "wheel 1"
    step $BLOWTRON $NORMAL "three notches down" "wheel -3"
    step $BLOWTRON $ATHLETIC "Athletic" "behaviour 1"
    step $GLOVE $ATHLETIC "two notches down, over the horn" "wheel -2"
    step $GLOVE $ATHLETIC "one down and one up" "wheel -1" "wheel 1 5"
    step $PISTOL $ATHLETIC "a notch with the wheel up" "$hold" "wheel -1 10"
    step $PISTOL $ATHLETIC "the stick at darts he has not" "vargame 2 0" "$hold" "stick $AT_DARTS 20"
    step $BLOWTRON $ATHLETIC "three notches down, past those darts" "wheel -3"
}

indoors 1
run "$INDOORS"
check "indoors"
steps=$n

# --- recorded, then replayed without the script --------------------------------------------
rec="$tmp/wheel.rec"
run "$INDOORS" --record "$(engine_path "$rec")"
check "recorded"
mkdir "$tmp/again"
out="$(LBA2_USER_DIR="$tmp/again" ctl_headless --fixed-dt 16 --replay "$(engine_path "$rec")" \
    --tick $((n * 40 + 60)) --exit 2>&1)" || fail "replay: engine exit $?"
summary="$(printf '%s\n' "$out" | grep -am1 'replay ended' | tr -d '\r')"
case "$summary" in
*"first hash mismatch -1"*) ;;
*) fail "replay: ${summary:-no summary}" ;;
esac

# --- off -------------------------------------------------------------------------------------
indoors 0
wanted="$(printf '%s' "$wanted" | awk -F'|' -v OFS='|' \
    '{ print $1, ($1 >= 14 ? "'"$SABRE $ATHLETIC"'" : "'"$SABRE $NORMAL"'"), $3 }')
"
run "$INDOORS"
check "weapon_wheel 0"

# --- outdoors, the Auto camera's zoom ----------------------------------------------------------
start "skipmodals 1
cam_follow 1
weapon_wheel 1
weapon_wheel_key $KEY
vargame 1 1
vargame 2 3
weapon 1
wait 20"
step $BALL $ATHLETIC "a notch for the camera" "wheel -1"
step $DARTS $ATHLETIC "a notch with the wheel up" "$hold" "wheel -1 10"
step $BALL $ATHLETIC "a notch with the original camera" "cam_follow 0" "wait 5" "wheel -1"
run "$OUTDOORS"
check "outdoors"

ticks="${summary##*: }"
pass "$steps switches indoors and 3 outdoors as wanted, none with it off, and a recording replays (${ticks%%,*})"
