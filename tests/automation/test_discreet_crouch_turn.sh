#!/usr/bin/env bash
# Crouched in Discreet, the hero must turn while Left or Right is held, not all at once later (#423).
#
# Holding the Behaviour action in Discreet plays GEN_ANIM_CACHE, and DoDir (OBJECT.CPP) skips its
# turn block while I_ACTION_M is down. ManualRealAngle goes on adding the turn up, so without the
# fix the crouched hero holds his heading and the first turn he makes after the release takes the
# whole sum in one step.
#
# Test: on the Desert Island save, in the open, hold a direction with the Behaviour action for 40
# ticks, then the direction alone. Read his heading twice in the crouch, 20 ticks apart, and on
# both sides of the release, 5 ticks apart. A turn is 1024 units a second, 16.4 a tick:
#   - fix on: about 328 over the 20 ticks and about 82 across the release, Left up and Right down;
#   - fix off, each way a player can switch it off: 0 crouched, and over 600 across the release.
# The crouch must be playing at both moments read in it, else the run says nothing.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=discreet_crouch_turn
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Desert Island.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"

DISCREET=3
CACHE=16

crouch() { # rules direction -> "<anim at 30> <anim at 50> <turn crouched> <turn across the release>"
    local dir t dumps=()
    dir="$(mktemp -d)"
    cp "$SAVE" "$dir/s.LBA"
    mkdir "$dir/user"
    for t in 30 50 58 63; do
        dumps+=(--exec-at "$t" "dumpstate $(engine_path "$dir/$t.json")")
    done
    # The direction alone starts at tick 60 or 61.
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 16 \
        --exec "${1}skipmodals 1; behaviour $DISCREET" \
        --exec-at 20 "input seq 0:$2+action:40/40:$2:20" "${dumps[@]}" --tick 65 --exit >/dev/null 2>&1
    python3 -c "import json,sys
h=[json.load(open(sys.argv[1]+'/%d.json'%t))['hero'] for t in (30,50,58,63)]
turn=lambda a,b: (b['beta']-a['beta']+2048)%4096-2048
print(h[0]['gen_anim'], h[1]['gen_anim'], turn(h[0],h[1]), turn(h[2],h[3]))" "$dir" 2>/dev/null
    rm -rf "$dir"
}

fails=""
check() { # name rules direction sign(1|-1) turns(1|0)
    local anim1 anim2 held release
    read -r anim1 anim2 held release <<<"$(crouch "$2" "$3")"
    if [ "$anim1" != "$CACHE" ] || [ "$anim2" != "$CACHE" ]; then
        fails="$fails
  $1: not crouched at both moments (anims '$anim1' '$anim2', want $CACHE)"
        return
    fi
    held=$((held * $4))
    release=$((release * $4))
    if [ "$5" = 1 ] && { [ "$held" -lt 300 ] || [ "$held" -gt 360 ] || [ "$release" -lt 50 ] || [ "$release" -gt 115 ]; }; then
        fails="$fails
  $1: turned $held over 20 ticks crouched and $release over the 5 round the release, want about 328 and 82"
    elif [ "$5" = 0 ] && { [ "$held" != 0 ] || [ "$release" -lt 600 ]; }; then
        fails="$fails
  $1: turned $held crouched and $release across the release, want 0 and over 600 (the original's)"
    fi
}
check "fix on, Left" "" left 1 1
check "fix on, Right" "" right -1 1
check "master off" "fix_retail 0; " left 1 0
check "own row off" "fix_retail 2; fix_discreet_turn 0; " left 1 0
check "settings_before fix_" "settings_before fix_; " left 1 0

[ -z "$fails" ] || fail "the crouched turn in Discreet:$fails"
pass "the hero turns while he crouches in Discreet with the fix, and all at once after it without"
