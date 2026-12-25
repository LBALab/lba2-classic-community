#!/usr/bin/env bash
# Items of the player's choice on the D-pad (#370): with dpad_items on, the inventory puts one on
# a direction, and the direction uses it in play as choosing it in the inventory does.
# DPADITEMS.H has the rules, tests/dpad_items the ones that need no game.
#
# The save has nearly every item of the inventory; the Pisto-Laser is in hand and under the cursor.
#
#   1. In the inventory, the weapon button held and a direction put the item under the cursor on
#      it; a second direction takes it from the first, the same one again takes it off, and the
#      cursor stays. A direction by itself moves the cursor, as ever. With the setting off the
#      gesture does nothing.
#   2. In play, the direction's use of an item leaves the state the inventory's does: a weapon,
#      the Protopack, the Nitro-Meca-Penguin and the lightning spell; so does the shortcut's key
#      on the keyboard. A script that waits for an item gets it, on a frame the throttle skips
#      too.
#   3. An item he doesn't have and an empty direction do nothing, and one the inventory refuses,
#      the lightning spell without the magic for it, isn't used. A key that is still down as the
#      inventory closes is no use either.
#   4. A session with a gesture and a use in it replays to the same state for a player with other
#      items, and leaves his lba2.cfg as it was.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise.
# Tier: medium
TESTNAME=dpad_items
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Wannies fragment.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"
RIGHT=1038 UP=1035 DOWN=1036 # the D-pad's scancodes; the inventory is on Left Shift, the weapon button on Left Alt
LASER=9 BELOW=30 BALL=1 SABRE=10 PROTOPACK=12 PENGUIN=14 LIGHTNING=19

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
cp "$SAVE" "$tmp/s.LBA"

# play <name> <commands before> <script at tick 20> [more arguments]: ends in $tmp/<name>.json,
# in a user folder of its own.
play() {
    local name="$1" before="$2" script="$3"
    shift 3
    mkdir -p "$tmp/$name"
    LBA2_USER_DIR="$tmp/$name" ctl_headless --load "$tmp/s.LBA" --fixed-dt 16 --exec "$before" \
        --exec-at 20 "$script" --tick 80 --dump-state "$tmp/$name.json" --exit "$@" >"$tmp/$name.txt" 2>&1 ||
        fail "$name: engine exit $?: $(grep -a 'never finished' "$tmp/$name.txt")"
}
# What the console answered to the four settings, up down left right, each time it was asked.
items() {
    tr -d '\r' <"$tmp/$1.txt" | sed -n 's/^\[control\] dpad_item_\(up\|down\|left\|right\) = //p' |
        paste -d' ' - - - - | paste -sd'|' -
}
# Where two runs' states differ, but for the clocks and the counts of keys.
differ() {
    python3 -c "
import json, sys
def walk(a, b, at):
    if isinstance(a, dict) and isinstance(b, dict):
        return [p for k in sorted(set(a) | set(b)) for p in walk(a.get(k), b.get(k), at + '/' + k)]
    if isinstance(a, list) and isinstance(b, list) and len(a) == len(b):
        return [p for i, (x, y) in enumerate(zip(a, b)) for p in walk(x, y, at + '/%d' % i)]
    return [] if a == b else ['%s: %s, %s' % (at, a, b)]
a, b = (json.load(open(f)) for f in sys.argv[1:3])
for d in (a, b):
    for k in ('timer_ref_hr', 'wall_ms', 'clock_src_ms', 'fps', 'input_flow', 'log', 'action_resets'):
        d.pop(k, None)
print('; '.join(walk(a, b, '')[:4]))
" "$(engine_path "$tmp/$1.json")" "$(engine_path "$tmp/$2.json")" | tr -d '\r'
}
same() { # same <run> <run> <what they are>
    local d
    d="$(differ "$1" "$2")"
    [ -z "$d" ] || fail "$3: $d"
}
hero() { python3 -c "import json, sys; print(json.load(open(sys.argv[1]))['hero']['$2'])" "$(engine_path "$tmp/$1.json")" | tr -d '\r'; }

OPEN="key lshift 3; wait 100 polls"
CLOSE="key lshift 3; wait 20 polls"
SHOW="dpad_item_up; dpad_item_down; dpad_item_left; dpad_item_right"
EMPTY="dpad_item_up -1; dpad_item_down -1; dpad_item_left -1; dpad_item_right -1"
give() { printf 'key lalt 9; wait 3 polls; key %s 3; wait 12 polls' "$1"; } # give <key>

# --- 1. in the inventory ---------------------------------------------------------------------
# To the right; to the up; there again, by C on the keyboard; to the right by N. Then Down alone,
# onto the item below, and that one to the up.
play gestures "dpad_items 1; $EMPTY" "$OPEN; $(give $RIGHT); $SHOW; $(give $UP); $SHOW; $(give c); $SHOW; \
$(give n); $SHOW; key $DOWN 3; wait 12 polls; $(give $UP); $CLOSE; $SHOW"
got="$(items gestures)"
[ -n "$got" ] || fail "the engine has no dpad_items: $(grep -am1 'dpad_item' "$tmp/gestures.txt" | tr -d '\r')"
want="-1 -1 -1 -1|-1 -1 -1 $LASER|$LASER -1 -1 -1|-1 -1 -1 -1|-1 -1 -1 $LASER|$BELOW -1 -1 $LASER"
[ "$got" = "$want" ] || fail "the gestures left the four, up down left right, at '$got', want '$want'"

play setting_off "dpad_items 0; $EMPTY" "$OPEN; $(give $RIGHT); $CLOSE; $SHOW"
[ "$(items setting_off)" = "-1 -1 -1 -1|-1 -1 -1 -1" ] || fail "with the setting off the gesture gave: '$(items setting_off)'"

# --- 2. in play --------------------------------------------------------------------------------
# From the Pisto-Laser's box, sixth column at the top: how to get to each item's, round the edge.
go_right() { local s="" n; for ((n = 0; n < $1; n++)); do s="$s; key right 2; wait 6 polls"; done; printf '%s' "$s"; }
go_down() { local s="" n; for ((n = 0; n < $1; n++)); do s="$s; key down 2; wait 6 polls"; done; printf '%s' "$s"; }
play nothing "dpad_items 1; $EMPTY" "wait 3 polls"
used() { # used <name> <item> <moves to it>
    play "inv_$1" "dpad_items 0" "$OPEN$3; key enter 3"
    play "pad_$1" "dpad_items 1; $EMPTY; dpad_item_right $2" "key $RIGHT 3"
    [ -n "$(differ nothing "inv_$1")" ] || fail "$1: chosen in the inventory it did nothing, so this shows nothing"
    same "inv_$1" "pad_$1" "$1: the inventory's use and the D-pad's differ"
}
used ball $BALL "$(go_right 2)"
used protopack $PROTOPACK "$(go_right 3)$(go_down 2)"
used penguin $PENGUIN "$(go_right 6)$(go_down 2)"
used lightning $LIGHTNING "$(go_right 4)$(go_down 1)"
play key_ball "dpad_items 1; $EMPTY; dpad_item_right $BALL" "key n 3"
same inv_ball key_ball "the inventory's use and that of the shortcut's key differ"
[ "$(hero pad_ball weapon)" = $BALL ] || fail "the magic ball on the D-pad is not in his hand"

# A villager waits for item 18, and answers in a dialogue, which is skipped here.
mkdir "$tmp/script"
LBA2_USER_DIR="$tmp/script" ctl_headless --load "$tmp/s.LBA" --fixed-timestep 100 --fixed-dt 8 \
    --exec "skipmodals 1; dpad_items 1; dpad_item_up 18; useitem trace 1; key $UP 1 5" --tick 40 --exit \
    >"$tmp/script.txt" 2>&1 || fail "the script's item: engine exit $?"
grep -qaE 'num=18 .*InvAct=18.* -> TRUE' "$tmp/script/adeline.log" ||
    fail "the script that waits for the item never got it from the D-pad"

# --- 3. what is no use --------------------------------------------------------------------------
play sabre "dpad_items 1; $EMPTY; dpad_item_right $SABRE" "key $RIGHT 3; wait 6 polls; key $UP 3"
same nothing sabre "an item he doesn't have or an empty direction did something"

# The first use takes all his magic, some 30 ticks into it, so there is none for the second.
play weak "dpad_items 1; $EMPTY; dpad_item_right $LIGHTNING" "key $RIGHT 3; wait 45 polls; key $RIGHT 3"
same pad_lightning weak "the lightning spell with no magic left did something"

# C gives the ball and stays down past the inventory: no use, until it is pressed again.
play held "dpad_items 1; $EMPTY" "$OPEN$(go_right 2); key lalt 9; wait 3 polls; key c 60; wait 12 polls; \
$CLOSE; dumpstate $(engine_path "$tmp/still_down.json"); wait 40 polls; key c 3"
[ "$(hero still_down weapon)" = $LASER ] || fail "the key still down from the inventory used the item it had just been given"
[ "$(hero held weapon)" = $BALL ] || fail "the key pressed again after the inventory did not use its item"

# --- 4. a replay ----------------------------------------------------------------------------------
mkdir "$tmp/rec" "$tmp/replay"
printf 'DPadItems: 1\nDPadItemUp: %s\nDPadItemDown: -1\nDPadItemLeft: -1\nDPadItemRight: %s\n' \
    $BALL $PROTOPACK >"$tmp/rec/lba2.cfg"
# The ball by Up, then in the inventory what is under the cursor on Right; then Right uses it.
play rec "wait 1" "key $UP 3; wait 10 polls; $OPEN; $(give $RIGHT); $CLOSE; key $RIGHT 3; wait 10 polls" \
    --record "$(engine_path "$tmp/s.rec")"
[ "$(hero rec weapon)" = $LASER ] || fail "the recorded session ends with weapon $(hero rec weapon) in hand, not the one given to the right"
# He has the same item on Right as the recording starts with, and others on the rest.
printf 'DPadItems: 0\nDPadItemUp: %s\nDPadItemRight: %s\n' $SABRE $PROTOPACK >"$tmp/replay/lba2.cfg"
LBA2_USER_DIR="$tmp/replay" ctl_headless --load "$tmp/s.LBA" --fixed-dt 16 --replay "$(engine_path "$tmp/s.rec")" \
    --tick 400 --dump-state "$tmp/replay.json" --exit >"$tmp/replay.txt" 2>&1 || fail "the replay: engine exit $?"
grep -qa 'replay ended.*first hash mismatch -1' "$tmp/replay.txt" ||
    fail "the session does not replay: $(grep -am1 'replay ended' "$tmp/replay.txt" || echo 'the replay said nothing')"
[ "$(hero replay weapon)" = $LASER ] || fail "the replay ends with weapon $(hero replay weapon) in hand, not $LASER"
got="$(tr -d '\r' <"$tmp/replay/lba2.cfg" | sed -n 's/^DPadItem\([A-Za-z]*\): *\([-0-9]*\).*/\1 \2/p' | sort | paste -sd, -)"
[ "$got" = "Down $PROTOPACK,Left $LIGHTNING,Right $PROTOPACK,Up $SABRE,s 0" ] ||
    fail "the replay left the player's own items at: $got"

pass "given, moved and taken off in the inventory; used by D-pad and key as from the inventory; replayed on another setup"
