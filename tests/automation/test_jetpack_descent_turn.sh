#!/usr/bin/env bash
# The Super Jetpack must turn while it comes down from a height to its float level (#748).
#
# Flying off a ledge, the hero is higher above the ground than the jetpack floats, so DoDir
# (OBJECT.CPP) plays GEN_ANIM_ARRIMAGE to bring him down, and returns before the turn for as long
# as it plays. Its anim also sets ANIM_MASTER_ROT, which the turn defers to, though the anim turns
# him nowhere. Before the fix, Left or Right did nothing until he was level again.
#
# Test: on the Wannies fragment save, put the hero on the roof above where he stands (y 6534; the
# open air starts past x 10200), switch to the Super Jetpack (J) and fly east off the edge. Hold
# Up+Left once he is coming down, and read his heading and anim at two moments of the descent:
#   - fix on: he turns about as fast as flying level (16 a tick at 60 Hz, against 16.4: the
#     descent anim's ANIM_MASTER_ROT has ManualRealAngle restart the move each frame, which drops
#     the leftover fraction, as the original's jump turn does), and no more: a turn applied twice
#     a frame (about 1920 over the 60 ticks) fails;
#   - fix off, each way a player can switch it off: he doesn't turn.
# Both moments must be in the descent anim, else the route didn't take him off the roof.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=jetpack_descent_turn
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Wannies fragment.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"

JETPACK=13 # SDL scancode for J, the shipped Super Jetpack key
ARRIMAGE=32

descent() { # rules -> "<anim at 190> <anim at 250> <turn between>"
    local dir
    dir="$(mktemp -d)"
    cp "$SAVE" "$dir/s.LBA"
    mkdir "$dir/user"
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 16 --exec "${1}skipmodals 1; godmode 1" \
        --exec-at 20 "teleport 9500 7000 23400 1024" --exec-at 90 "key $JETPACK 10" --exec-at 120 "input up 400" \
        --exec-at 186 "input up+left 200" --exec-at 190 "dumpstate $(engine_path "$dir/a.json")" \
        --exec-at 250 "dumpstate $(engine_path "$dir/b.json")" --tick 252 --exit >/dev/null 2>&1
    python3 -c "import json,sys
a=json.load(open(sys.argv[1]))['hero']; b=json.load(open(sys.argv[2]))['hero']
print(a['gen_anim'], b['gen_anim'], (b['beta'] - a['beta']) % 4096)" "$dir/a.json" "$dir/b.json" 2>/dev/null
    rm -rf "$dir"
}

fails=""
check() { # name rules turns(1|0)
    local got anim1 anim2 turn
    got="$(descent "$2")"
    read -r anim1 anim2 turn <<<"$got"
    if [ "$anim1" != "$ARRIMAGE" ] || [ "$anim2" != "$ARRIMAGE" ]; then
        fails="$fails
  $1: not coming down at both moments (anims '$anim1' '$anim2', want $ARRIMAGE): the route missed the drop"
    elif [ "$3" = 1 ] && { [ "$turn" -lt 600 ] || [ "$turn" -gt 1300 ]; }; then
        fails="$fails
  $1: turned $turn over 60 ticks coming down, want about 960 (600 to 1300)"
    elif [ "$3" = 0 ] && [ "$turn" != 0 ]; then
        fails="$fails
  $1: turned $turn coming down, want 0 (the original's)"
    fi
}
check "fix on" "" 1
check "master off" "fix_retail 0; " 0
check "own row off" "fix_retail 2; fix_jetpack_turn 0; " 0
check "settings_before fix_" "settings_before fix_; " 0

[ -z "$fails" ] || fail "the Super Jetpack's turn coming down:$fails"
pass "the Super Jetpack turns coming down with the fix, and holds its heading without it"
