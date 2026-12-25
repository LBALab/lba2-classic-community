#!/usr/bin/env bash
# A cube's objects edited as text run in the engine, and unedited come back byte for byte.
#
#   1. scene_asm.py --check: every scene of this data's SCENE.HQR, records and scripts, through
#      the disassembler's text and back, is the same bytes, also read back out of an archive
#      written anew.
#      scene_lint.py gets through all of them as well.
#   2. The opening scene, edited: Twinsen's Track walks on to a second point, and Zoe's Life
#      says one more line and sets a cube variable. Both scripts get longer, so the rest of
#      them, the jumps, what other scripts hand to them, and the scenes behind this one in the
#      archive all move. The engine plays the edit, and Zoe's script goes on behind it.
#   3. A save from the scene as it was starts the edited one afresh: its places in the scripts
#      are no longer theirs. In the unedited scene it goes on where Twinsen stood.
#   4. The opening scene with a new object: the guest docs/SCRIPTS.md adds, as the page has
#      him. He waits while the opening plays, walks between two track points once Zoe is gone,
#      answers Twinsen and complains when hit. The save from before he was there starts the
#      scene afresh with him in it, and one from then on keeps him where he was.
#
# Local-only (needs the binary, retail data and python3); skips cleanly otherwise.
# Tier: medium
TESTNAME=scene_asm
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "no python3"

scenes=""
for f in "$LBA2_GAME_DIR"/[Ss][Cc][Ee][Nn][Ee].[Hh][Qq][Rr]; do [ -f "$f" ] && scenes="$f"; done
[ -n "$scenes" ] || skip "no SCENE.HQR in $LBA2_GAME_DIR"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# --- 1. text and back --------------------------------------------------------------------------
python3 "$REPO/scripts/dev/scene_asm.py" "$scenes" --check >"$tmp/check.out" 2>&1 ||
    fail "the round trip: $(grep -m3 FAIL "$tmp/check.out" || tail -2 "$tmp/check.out")"
python3 "$REPO/scripts/dev/scene_lint.py" "$scenes" >"$tmp/lint.out" 2>&1 || fail "the lint: $(tail -2 "$tmp/lint.out")"

# --- 2. the edit -------------------------------------------------------------------------------
# A second install, of links (copies on Windows, as in test_profile_bind.sh), with its own scenes.
install="$tmp/install"
mkdir -p "$install" "$tmp/user"
for f in "$LBA2_GAME_DIR"/*; do
    [ "$f" = "$scenes" ] || ln -s "$f" "$install/" 2>/dev/null
done
[ -n "$(ls -A "$install")" ] || skip "cannot link or copy the game data to a second folder"
cp "$scenes" "$install/SCENE.HQR"

# In the retail scene Twinsen walks from point 2 to point 0 (4224, 3296); point 1 is (6016, 3424).
python3 "$REPO/scripts/dev/scene_disasm.py" "$scenes" --cube 0 | tr -d '\r' | awk 'NR == 1 { print "GARDEN = 1" } { print }
    $1 == "==" { obj = $3 }
    obj == 0 && /GOTO_POINT point=0$/ { print "GOTO_POINT point=GARDEN" }
    obj == 4 && /MESSAGE text=0$/ { print "MESSAGE text=100"; print "SET_VAR_CUBE var=70 value=77" }' >"$tmp/cube0.txt"
[ "$(grep -cE '^(GOTO|MESSAGE|SET)' "$tmp/cube0.txt")" = 3 ] || skip "this data's opening scene is another one"

play() { # play <name> <ticks> <args...>: the state after that many ticks, in <name>.json
    local name=$1 ticks=$2
    shift 2
    ctl --game-dir "$install" --user-dir "$tmp/user" --language English --fixed-dt 16 --exec "skipmodals 1" "$@" \
        --tick "$ticks" --dump-state "$tmp/$name.json" --exit >"$tmp/$name.out" 2>&1 ||
        fail "$name: the engine failed: $(tail -2 "$tmp/$name.out")"
}
opening() { # opening <name>: where Twinsen stopped, the edit's variable, and what Zoe sets last
    jget "$tmp/$1.json" "'x=%d var70=%s met=%s' % (d['hero']['x'] // 1000, d['vars_cube']['nonzero'].get('70', 0), d['vars']['nonzero'].get('40', 0))"
}

play retail 700 --exec-at 150 "savebug before"
got="$(opening retail)"
[ "$got" = "x=4 var70=0 met=1" ] || fail "the opening as it is: got '$got', want 'x=4 var70=0 met=1'"
before="$(find "$tmp/user" -iname 'before.lba')"
[ -n "$before" ] || fail "savebug wrote no save"
play kept 5 --load "$before"

python3 "$REPO/scripts/dev/scene_asm.py" "$scenes" --cube 0 "$tmp/cube0.txt" -o "$install/SCENE.HQR" >"$tmp/asm.out" 2>&1 ||
    fail "the edit does not assemble: $(head -3 "$tmp/asm.out")"
grep -q warning "$tmp/asm.out" && fail "a warning for a sound edit: $(grep -m1 warning "$tmp/asm.out")"
play edited 700
got="$(opening edited)"
[ "$got" = "x=5 var70=77 met=1" ] || fail "the edited opening: got '$got', want 'x=5 var70=77 met=1'"

# --- 3. a save from before the edit ------------------------------------------------------------
# Twinsen starts at point 2 (7856, 3504) and is well past it at the save.
play afresh 5 --load "$before"
got="$(jget "$tmp/kept.json" "d['hero']['x']") $(jget "$tmp/afresh.json" "d['hero']['x']")"
[ "${got% *}" -lt 7000 ] && [ "${got#* }" = 7856 ] || fail "the old save: Twinsen at x '$got', in the scene as it was and in the edited one"

# --- 4. a new object ---------------------------------------------------------------------------
tr -d '\r' <"$REPO/docs/SCRIPTS.md" | sed -n '/^; guest.txt/,/^```/{/^```/!p;}' >"$tmp/guest.txt"
[ -s "$tmp/guest.txt" ] || fail "no guest.txt in docs/SCRIPTS.md"
python3 "$REPO/scripts/dev/scene_asm.py" "$scenes" --cube 0 "$tmp/guest.txt" -o "$install/SCENE.HQR" >"$tmp/guest.out" 2>&1 ||
    fail "the guest does not assemble: $(head -3 "$tmp/guest.out")"
grep -q warning "$tmp/guest.out" && fail "a warning for the guest: $(grep -m1 warning "$tmp/guest.out")"
guest() { # guest <name>: how many objects the scene has and where he is
    jget "$tmp/$1.json" "'%d %d %d' % (d['scene']['num_objects'], d['actors'][-1]['x'], d['actors'][-1]['z'])"
}

play opening 700
got="$(opening opening), $(guest opening)"
[ "$got" = "x=4 var70=0 met=1, 7 9000 2800" ] || fail "the opening beside the guest: got '$got'"

# The game variable at 2: Zoe has gone out. Points 3 and 2 are at x 9648 and 7856.
play right 300 --exec-at 1 "vargame 40 2" --exec-at 290 "savebug guest"
play left 420 --exec-at 1 "vargame 40 2"
right="$(guest right)" left="$(guest left)"
[ "$(echo "$right" | cut -d' ' -f2)" -gt 9200 ] && [ "$(echo "$left" | cut -d' ' -f2)" -lt 8600 ] ||
    fail "the guest does not walk between the two points: '$right', then '$left'"

play answers 520 --exec-at 1 "vargame 40 2" --exec-at 300 "teleport actor 6; lifetrace 6" --exec-at 310 "input search 3"
grep -q "obj=6 MESSAGE dial=600" "$tmp/answers.out" || fail "the guest does not answer Twinsen"
# Twinsen in his way, facing him, with his fists
play hit 520 --exec-at 1 "vargame 40 2" --exec-at 350 "teleport 8400 2048 3620 1024; behaviour 2" \
    --exec-at 400 "input action 100"
[ "$(jget "$tmp/hit.json" "d['vars_cube']['nonzero'].get('70', 0)")" -gt 0 ] || fail "the guest does not notice a hit"

play joined 5 --load "$before"
got="$(jget "$tmp/joined.json" "d['hero']['x']"), $(guest joined)"
[ "$got" = "7856, 7 9000 2800" ] || fail "the save from before the guest: got '$got'"
play stays 11 --load "$(find "$tmp/user" -iname 'guest.lba')"
got="$(guest stays)"
[ "${got##* }" -gt 3700 ] || fail "a save with the guest: he is at '$got', and was at '$right'"

pass "$(tail -1 "$tmp/check.out" | tr -d '\r'); $(tail -1 "$tmp/lint.out" | tr -d '\r'); $(tr -d '\r' <"$tmp/asm.out"); $(tr -d '\r' <"$tmp/guest.out"), who walks and answers"
