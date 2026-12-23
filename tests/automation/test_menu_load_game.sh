#!/usr/bin/env bash
# The new menu's Load game page (SOURCES/OPTIONS/, docs/plan/MENU_PLAN.md): the saves in the save
# folder, from the title, over a game and by play's Load key.
#
#   1. Every save has a row, by name, AUTOSAVE last, more than the 32 the prototype held; it opens on
#      AUTOSAVE. Page Up, Page Down, Home and End move by the screen and to the ends; the same by pad.
#   2. A save loads the game that --load gives, and becomes the current save.
#   3. Of two saves with the same name, each row loads its own file.
#   4. A damaged save is refused, the page stays up and says so until the cursor moves
#      or the player goes back.
#   5. Delete asks, on No; No and Esc delete nothing, Yes that one file. With the last save gone the
#      page closes, and Load Game is off the menu.
#   6. Play's Load key: Esc goes back to the same game, Enter loads, and with no save nothing opens.
#   7. An automatic name is shown without its dash and seconds.
# Tier: big
TESTNAME=menu_load_game
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "python3 needed to make the saves"
software_renderer
export LC_ALL=C
SAVES="$REPO/tests/savegame/corpus/saves/steam_classic_2023"
LBA2_TEST_SAVE="$SAVES/Anon1.LBA"
[ -f "$LBA2_TEST_SAVE" ] && [ -f "$SAVES/Pearl.LBA" ] || skip "fixture saves missing in $SAVES"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# named <from> <to> <name>: a copy of a save with another name inside it
named() {
    python3 - "$@" <<'PY'
import sys
b = open(sys.argv[1], "rb").read()
end = b.index(b"\0", 5)
open(sys.argv[2], "wb").write(b[:5] + sys.argv[3].encode() + b[end:])
PY
}

# boot <name> <folder> <script> [args]: a run over one of the save folders below
boot() {
    local name=$1 d="$tmp/$1" text=$3
    mkdir -p "$d/save"
    "$2" "$d/save"
    (cd "$d/save" && ls) >"$tmp/$name.before"
    printf 'menutrace 1\nmenu_system 1\n%b' "$text" >"$tmp/$name.cfg"
    shift 3
    ctl --user-dir "$(engine_path "$d")" --language English --resolution 640x480 --fixed-dt 16 \
        --exec-file "$(engine_path "$tmp/$name.cfg")" "$@" >"$tmp/$name.out" 2>"$tmp/$name.err" </dev/null
    echo $? >"$tmp/$name.rc"
    (cd "$d/save" && ls) >"$tmp/$name.after"
}
RUNS=()
run() {
    while [ "$(jobs -rp | wc -l)" -ge 4 ]; do sleep 0.05; done
    RUNS+=("$1")
    boot "$@" &
}

# the folders: Anon1 is in cube 42, Pearl in another
two() { cp "$SAVES/Anon1.LBA" "$SAVES/Pearl.LBA" "$1"; }
one() { cp "$SAVES/Pearl.LBA" "$1"; }
none() { :; }
forty() {
    local i
    for i in $(seq -w 1 40); do named "$SAVES/Pearl.LBA" "$1/s$i.LBA" "Save $i"; done
    named "$SAVES/Anon1.LBA" "$1/autosave.lba" AUTOSAVE
}
same() {
    named "$SAVES/Anon1.LBA" "$1/a.LBA" Twin
    named "$SAVES/Pearl.LBA" "$1/b.LBA" Twin
}
damaged() {
    cp "$SAVES/Anon1.LBA" "$1"
    head -c $(($(wc -c <"$SAVES/Pearl.LBA") / 2)) "$SAVES/Pearl.LBA" >"$1/Pearl.LBA"
}
auto() {
    named "$SAVES/Pearl.LBA" "$1/auto.LBA" "Citadel Island - 2026-05-17 14-30-00"
}

# At the title with no current save the rows are New Game, Load Game, Options Menu, Quit.
OPEN='waitfor title\nkey down 2\nwaitfor cursor Load Game\nkey enter 2\nwaitfor menu Load game\nwait 4 polls\nonscreen\n'
k() { printf 'key %s 2\\nwait 6 polls\\nonscreen\\n' "$1"; }
T=(--boot title --tick 20 --exit)
# scancodes: F3 (Load) 60, Page Up 75, Page Down 78, Home 74, End 77; the pad's shoulders 1033 and 1034
run keys forty "$OPEN$(k 74)$(k 78)$(k 78)$(k 75)$(k 77)$(k up)$(k down)$(k down)exit\n" "${T[@]}"
run pad forty "$OPEN$(k 1033)$(k 1034)exit\n" "${T[@]}"
run load two "$OPEN$(k up)key enter 2\nwaitfor play\nstatus\n" --boot title --tick 60 --exit
run same_a same "$OPEN$(k up)key enter 2\nwaitfor play\nstatus\n" "${T[@]}"
run same_b same "${OPEN}key enter 2\nwaitfor play\nstatus\n" "${T[@]}"
run damaged damaged "$OPEN$(k enter)$(k up)exit\n" "${T[@]}"
run damaged_esc damaged "${OPEN}key enter 2\nwait 6 polls\nkey esc 2\nwaitfor menu Game menu\nwait 6 polls\nonscreen\nexit\n" "${T[@]}"
run small two "waitfor play\nwait 10\nkey 60 2\nwaitfor menu Load game\nwait 6 polls\nonscreen\nkey delete 2\nwait 6 polls\nkey esc 2\nwait 6 polls\nkey esc 2\nwaitfor play\n" \
    --load Anon1 --tick 60 --exit --resolution 320x240
run del two "${OPEN}key delete 2\nwait 6 polls\nkey enter 2\nwait 6 polls\nkey delete 2\nwait 6 polls\nkey esc 2\nwait 6 polls\nonscreen\n\
key delete 2\nwait 6 polls\nkey down 2\nwait 6 polls\nkey enter 2\nwait 6 polls\nonscreen\nexit\n" "${T[@]}"
run del_last one "${OPEN}key delete 2\nwait 6 polls\nkey down 2\nwait 6 polls\nkey enter 2\nwaitfor title\nonscreen\nexit\n" "${T[@]}"
PLAY='waitfor play\nwait 20\n'
run key_esc two "${PLAY}key 60 2\nwaitfor menu Load game\nonscreen\nkey esc 2\nwaitfor play\nstatus\n" --load Anon1 --tick 80 --exit
run key_load two "${PLAY}key 60 2\nwaitfor menu Load game\nkey down 2\nwaitfor cursor Pearl\nkey enter 2\nwaitfor play\nwait 4\nstatus\n" --load Anon1 --tick 80 --exit
run key_none none "${PLAY}key 60 2\nwait 10\nonscreen\nstatus\n" --load "$(engine_path "$SAVES/Anon1.LBA")" --tick 80 --exit
run flag two '' --load Anon1 --tick 1 --dump-state "$(engine_path "$tmp/flag.json")" --exit
run load_dump two "$OPEN$(k up)key enter 2\nwaitfor play\n" --boot title --tick 1 --dump-state "$(engine_path "$tmp/load_dump.json")" --exit
run key_esc_dump two "waitfor play\nkey 60 2\nwaitfor menu Load game\nkey esc 2\nwaitfor play\n" --load Anon1 --tick 2 \
    --dump-state "$(engine_path "$tmp/key_esc_dump.json")" --exit
run auto auto "${OPEN}exit\n" "${T[@]}"
wait
for n in "${RUNS[@]}"; do
    [ "$(cat "$tmp/$n.rc" 2>/dev/null)" = 0 ] || fail "$n: the run failed: $(tail -2 "$tmp/$n.err")"
    ! grep '\[INFO\] menu: problem' "$tmp/$n/adeline.log" || fail "$n: the menu traced a problem"
done
cursors() { sed -n 's/^\[control\] onscreen: .*cursor //p' "$tmp/$1.out" | paste -sd, -; }
screens() { sed -n 's/^\[control\] onscreen: //p' "$tmp/$1.out" | paste -sd'|' -; }
traced() { grep -q "\[INFO\] menu: $2" "$tmp/$1/adeline.log"; }
cube() { sed -n 's/.*Cube: \([0-9]*\) .*/\1/p' "$tmp/$1.out" | tail -1; }
gone() { diff "$tmp/$1.before" "$tmp/$1.after" | sed -n 's/^[<>] //p' | grep -v '^shoot$' | paste -sd, -; }
name_in() { python3 -c 'import sys; b = open(sys.argv[1], "rb").read(); print(b[5:b.index(b"\0", 5)].decode("cp850"))' "$1"; }


# --- 1. the rows, and moving -------------------------------------------------------------------
[ "$(cursors keys)" = "AUTOSAVE,Save 01,Save 04,Save 07,Save 04,AUTOSAVE,Save 40,AUTOSAVE,Save 01" ] \
    || fail "moving through 40 saves: $(cursors keys)"
[ "$(cursors pad)" = "AUTOSAVE,Save 38,AUTOSAVE" ] || fail "the pad's shoulders: $(cursors pad)"
traced keys 'view first=38 visible=3 total=41' || fail "the list does not hold 41 rows"

# --- 2. loading --------------------------------------------------------------------------------
[ "$(cube load)" = 42 ] || fail "Anon1 loaded cube $(cube load)"
same_state() { # same_state <a> <b>: the two dumps, all the game's own state
    python3 - "$tmp/$1.json" "$tmp/$2.json" <<'PY'
import json, sys
a, b = (json.load(open(p)) for p in sys.argv[1:3])
game = ["scene", "hero", "inventory", "vars", "vars_cube"]
bad = [k for k in game if a[k] != b[k]]
if bad:
    sys.exit("they differ in: " + " ".join(bad))
PY
}
same_state load_dump flag || fail "Load game's game is not the one --load gives"
[ "$(name_in "$tmp/load/save/current.lba")" = CURRENT ] || fail "the loaded game is not the current save"

# --- 3. two saves of one name ------------------------------------------------------------------
[ "$(cube same_a)" = 42 ] && [ "$(cube same_b)" = 113 ] || fail "two saves named Twin loaded cubes $(cube same_a) and $(cube same_b)"

# --- 4. a damaged save -------------------------------------------------------------------------
traced damaged 'refuse .*Pearl.LBA' && traced damaged 'say This save is damaged' || fail "a damaged save was not refused, or nothing said so"
[ "$(cursors damaged)" = "Pearl,Pearl,Anon1" ] || fail "after a refusal: $(screens damaged)"
for n in damaged damaged_esc; do
    [ "$(grep '\[INFO\] menu: say' "$tmp/$n/adeline.log" | tail -1 | tr -d '\r')" = '[INFO] menu: say ' ] \
        || fail "$n: the refusal is still said"
done

# At 320x240 there is no room for the picture: a row is still drawn, and Delete still asks.
traced small 'view first=. visible=1 total=2' && traced small 'answer no (esc)' || fail "at 320x240: $(screens small)"

# --- 5. delete ---------------------------------------------------------------------------------
traced del 'answer no$' && traced del 'answer no (esc)' || fail "delete does not start on No, or Esc is not No"
[ "$(cursors del)" = "Pearl,Pearl,Anon1" ] || fail "around a delete: $(screens del)"
[ "$(gone del)" = Pearl.LBA ] || fail "delete took: $(gone del)"
[ "$(gone del_last)" = Pearl.LBA ] || fail "deleting the last save took: $(gone del_last)"
[ "$(screens del_last)" = "menu Load game, cursor Pearl|menu Game menu, cursor Options Menu" ] || fail "with the last save gone: $(screens del_last)"
for n in keys pad load same_a damaged key_esc; do
    [ -z "$(gone "$n" | tr , '\n' | grep -v '^current.lba$')" ] || fail "$n: files came or went: $(gone "$n")"
done

# --- 6. play's Load key ------------------------------------------------------------------------
[ "$(cursors key_esc)" = Anon1 ] && [ "$(cube key_esc)" = 42 ] || fail "the Load key, then Esc: $(screens key_esc), cube $(cube key_esc)"
same_state key_esc_dump flag || fail "the Load key, then Esc, changed the game"
[ "$(cube key_load)" = 113 ] || fail "the Load key loaded cube $(cube key_load)"
[ "$(screens key_none)" = play ] || fail "the Load key with no save: $(screens key_none)"

# --- 7. automatic names ------------------------------------------------------------------------
[ "$(cursors auto)" = "Citadel Island 2026-05-17 14-30" ] || fail "an automatic name is shown as: $(cursors auto)"

pass "every save listed, each row its own file, a damaged one refused, delete asks, and play's Load key"
