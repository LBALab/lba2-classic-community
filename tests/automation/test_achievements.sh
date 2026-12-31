#!/usr/bin/env bash
# Achievements (docs/ACHIEVEMENTS.md): each is earned once, by the player, from the game's own
# state, and the file that keeps them survives a death, a load and damage.
#
# The rules and the file format have a host test (tests/achieve). What needs the engine is where
# it looks from: once a turn of the main loop, at the scene that is really there. So this plays
# one of each kind from a save, with the setting on:
#   - a variable: Baldino hands over the upgraded jetpack (variable 117, scene 138);
#   - a scene: Island CX, and not the passage before it, which is in the same chapter;
#   - a script's moment that leaves nothing behind: the jump through the hoop (scene 90).
# The saves are made here with the console and the setting off, as a game begun before the setting
# was on: it earns what the save shows first, and then the deed.
#
# Then nothing twice (a second run, a load and the deed again, a death with a clover), nothing for
# a cheat, a replay or the attract reel, and a damaged file read for what it still says.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus.
# Tier: medium
TESTNAME=achievements
. "$(dirname "$0")/lib.sh"
precheck
software_renderer
command -v python3 >/dev/null 2>&1 || skip "no python3 (needed to read a state dump)"
CORPUS="$REPO/tests/savegame/corpus/saves/steam_classic_2023"
for s in Dissidents "Island CX" "Desert Island" ICX Sword; do
    [ -f "$CORPUS/$s.LBA" ] || skip "no corpus save: $s"
done

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# play <player> <save> <ticks> <script> [args...]: a run of that player's folder. $got is what
# it unlocked, in order; the run's output is in $tmp/<player>.out.
play() {
    local player="$1" save="$2" ticks="$3" script="$4"
    shift 4
    ctl --user-dir "$(engine_path "$tmp/$player")" --language English --fixed-dt 16 \
        --load "$(engine_path "$save")" --exec "skipmodals 1; $script" "$@" --tick "$ticks" --exit \
        >"$tmp/$player.out" 2>&1 </dev/null || fail "$player: the run failed: $(tail -2 "$tmp/$player.out")"
    got="$(sed -n 's/^\[INFO\] Achievement unlocked: //p' "$tmp/$player.out" | tr -d '\r' | tr '\n' ' ')"
    got="${got% }"
}
player() { # player <name>: a folder of its own, with the setting on
    mkdir -p "$tmp/$1"
    printf 'Achievements: 1\n' >"$tmp/$1/lba2.cfg"
}
want() { # want <what this is> <ids>
    [ "$got" = "$2" ] || fail "$1: wanted '$2', got '$got'"
}
said() { tr -d '\r' <"$tmp/$1.out" | grep -qF -- "$2" || fail "$1: no line '$2'"; }

# --- the setting off: the saves, and not a word ------------------------------------------------
play make "$CORPUS/Dissidents.LBA" 61 "cube 90; wait 20; teleport 14336 3900 8100 2048; wait 40; savebug hoop"
want "the setting off" ""
play make "$CORPUS/Island CX.LBA" 25 \
    "wait 20; vargame 117 0; vargame 127 1; vargame 124 3; varcube 0 1; savebug jetpack"
play make "$CORPUS/Desert Island.LBA" 30 "wait 20; teleport 6000 4000 6000; wait 5; savebug sea"
saves="$tmp/make/save/bugs"
for s in hoop jetpack sea; do [ -s "$saves/$s.lba" ] || fail "the save '$s' was not written"; done
[ ! -e "$tmp/make/achievements.txt" ] || fail "the setting off wrote achievements.txt"

# --- a scene, and a player who already has the rest --------------------------------------------
player scene
passage="rainman dino_buddy its_magic ball_of_sendell moonlander super_upgrade protection ferryman_song gazogem_secrets"
play scene "$CORPUS/ICX.LBA" 60 ""
want "a save made in the passage to Island CX" "$passage"
play scene "$CORPUS/ICX.LBA" 60 ""
want "the same save again" ""
play scene "$CORPUS/Sword.LBA" 60 "wait 20; ach"
want "a save made on Island CX" "island_cx"
said scene "achievements: 10 of 20"

# --- a variable, set by a script in play -------------------------------------------------------
player jetpack
play jetpack "$saves/jetpack.lba" 700 "wait 5; ach; wait 650; ach"
want "Baldino's upgrade" "rainman dino_buddy its_magic ball_of_sendell moonlander protection super_upgrade"
said jetpack "achievements: 6 of 20"
said jetpack "achievements: 7 of 20"

# --- a script's moment, then the save again and the jump again ---------------------------------
jump="wait 20; input action 5; wait 200"
player hoop
play hoop "$saves/hoop.lba" 300 "wait 20; ach"
[[ " $got " != *" dogs_out "* ]] || fail "the hoop: earned by standing in front of it"
had="$got"
rm "$tmp/hoop/achievements.txt"
mkdir -p "$tmp/hoop/save/bugs"
cp "$saves/hoop.lba" "$tmp/hoop/save/bugs/"
play hoop "$saves/hoop.lba" 520 "$jump; loadbug hoop; $jump"
want "the hoop, twice" "$had dogs_out"

# --- a death, with a clover to spare -----------------------------------------------------------
clovers() { python3 -c "import json,sys; print(json.load(open(sys.argv[1]))['vars']['nonzero'].get('251', 0))" "$1" | tr -d '\r'; }
player sea
state="$(engine_path "$tmp/sea")"
play sea "$saves/sea.lba" 400 "wait 2; dumpstate $state/before.json; wait 350; dumpstate $state/after.json"
[ "$(clovers "$tmp/sea/before.json") $(clovers "$tmp/sea/after.json")" = "2 1" ] ||
    fail "the sea: no clover used, so nobody died"
want "a drowning" "rainman"

# --- cheats: what comes of one isn't earned, nor by saving and loading it ----------------------
player cheat
play cheat "$saves/sea.lba" 60 "wait 5; vargame 161 2; cube 177; wait 20; ach; savebug cheated"
want "a cheat" "rainman"
said cheat "this game has been changed by a cheat"
said cheat "[-] free_joe"
said cheat "[-] island_cx"
play cheat "$tmp/cheat/save/bugs/cheated.lba" 60 ""
want "the cheat's save" ""
# an earlier save, where neither holds, takes the mark away; then it can be earned
play cheat "$saves/sea.lba" 60 ""
play cheat "$CORPUS/Sword.LBA" 60 ""
[[ " $got " = *" island_cx "* ]] || fail "an achievement a cheat brought about can't be earned any more"
play cheat "$saves/sea.lba" 20 "ach unlock on_track; ach reset island_cx; wait 5; ach"
want "ach unlock" "on_track"
said cheat "[ ] island_cx"

# --- nobody's play: a recording's replay and the attract reel ----------------------------------
player taped
play taped "$saves/hoop.lba" 300 "$jump" --record "$(engine_path "$tmp/on.rec")"
want "the hoop while recording" "$had dogs_out"
[ -s "$tmp/on.rec" ] || fail "no recording was made"
player reel
# longer than the recording: what it leaves at its end is not the player's either
ctl --user-dir "$(engine_path "$tmp/reel")" --replay "$(engine_path "$tmp/on.rec")" --fixed-dt 16 --tick 400 --exit \
    >"$tmp/reel.out" 2>&1 </dev/null || fail "the replay failed: $(tail -2 "$tmp/reel.out")"
said reel "[rec] replay ended"
play reel "$CORPUS/Sword.LBA" 60 "" --demo
[ ! -e "$tmp/reel/achievements.txt" ] || fail "a replay or the attract reel earned: $(tr '\n' ' ' <"$tmp/reel/achievements.txt")"

# --- a damaged file: a line in the log, and what it still says ---------------------------------
player damaged
printf 'achievements 1\ndone rainman\ndone wrong\n\001\002\003\ndone item 99\n' >"$tmp/damaged/achievements.txt"
play damaged "$saves/sea.lba" 60 "wait 5; ach"
want "a file with damaged lines" ""
said damaged "is damaged, 3 line(s) left out"
said damaged "achievements: 1 of 20"
head -c 9000 /dev/urandom >"$tmp/damaged/achievements.txt"
play damaged "$saves/sea.lba" 60 ""
said damaged "starting with none"
want "a file that isn't one" "rainman"

pass "a variable, a scene and a script's moment each earn one, once; a cheat, a replay and the reel none"
