#!/usr/bin/env bash
# The new menu's Save game page (SOURCES/OPTIONS/, docs/plan/MENU_PLAN.md), from the game menu and
# by play's Save key. It writes players' saves, so each arm says which files changed.
#
#   1. Every save has a row, then New save, and no AUTOSAVE. It opens on New save.
#   2. New save with a keyboard takes a typed name, capitals and keys that overlap too, and writes
#      the file today's screen writes, byte for byte. Esc drops the name. A name taken, or one whose
#      file the lists would leave out, is refused, and nothing is written.
#   3. New save without a keyboard is named by the game.
#   4. Saving over asks, on No; No and Esc write nothing. Yes writes that one file. A typed name
#      stays, an automatic one is made afresh. With menu_ask_overwrite off it opens on the save
#      being played and writes over it at once, and Load, on that same save, brings it back.
#   5. A save that cannot be written says so, the page stays up, and every file is as it was.
#   6. From the game menu the cursor is back on Save Game; by the Save key, in play. The game goes on
#      as after today's screen.
# Tier: big
TESTNAME=menu_save_game
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "python3 needed to make the saves"
software_renderer
export LC_ALL=C
SAVES="$REPO/tests/savegame/corpus/saves/steam_classic_2023"
[ -f "$SAVES/Anon1.LBA" ] && [ -f "$SAVES/Pearl.LBA" ] || skip "fixture saves missing in $SAVES"

tmp="$(mktemp -d)"
trap 'chmod -R u+w "$tmp"; rm -rf "$tmp"; _lib_cleanup' EXIT

# named <from> <to> <name>: a copy of a save with another name inside it
named() {
    python3 - "$@" <<'PY'
import sys
b = open(sys.argv[1], "rb").read()
end = b.index(b"\0", 5)
open(sys.argv[2], "wb").write(b[:5] + sys.argv[3].encode() + b[end:])
PY
}
sums() { (cd "$1" && for f in *; do [ -f "$f" ] && printf '%s %s\n' "$(cksum <"$f" | tr ' ' .)" "$f"; done); }

# boot <name> <folder> <menu_system> <script> [args]
boot() {
    local name=$1 d="$tmp/$1" sys=$3 text=$4
    mkdir -p "$d/save/shoot"
    "$2" "$d/save"
    sums "$d/save" >"$tmp/$name.before"
    printf 'menutrace 1\nmenu_system %s\n%b' "$sys" "$text" >"$tmp/$name.cfg"
    shift 4
    ctl --user-dir "$(engine_path "$d")" --language English --resolution 640x480 --fixed-dt 16 \
        --exec-file "$(engine_path "$tmp/$name.cfg")" "$@" >"$tmp/$name.out" 2>"$tmp/$name.err" </dev/null
    echo $? >"$tmp/$name.rc"
    sums "$d/save" >"$tmp/$name.after"
}
RUNS=()
run() {
    while [ "$(jobs -rp | wc -l)" -ge 4 ]; do sleep 0.05; done
    RUNS+=("$1")
    boot "$@" &
}

AUTO="Citadel Island - 2026-05-17 14-30-00"
two() { cp "$SAVES/Anon1.LBA" "$SAVES/Pearl.LBA" "$1"; named "$SAVES/Pearl.LBA" "$1/autosave.lba" AUTOSAVE; }
auto() { cp "$SAVES/Anon1.LBA" "$1"; named "$SAVES/Pearl.LBA" "$1/$AUTO.LBA" "$AUTO"; }
pearl() { cp "$SAVES/Pearl.LBA" "$1"; }
none() { :; }
locked() { two "$1"; chmod a-w "$1"; }
readonly_file() { two "$1"; chmod a-w "$1/Pearl.LBA"; }

# type <letters>: one key after another, by scancode (a is 4, space 44)
type() {
    python3 - "$1" <<'PY'
import sys
for c in sys.argv[1]:
    print("key %d 2\\nwait 5 polls\\n" % (44 if c == " " else ord(c) - 93), end="")
PY
}
k() { printf 'key %s 2\\nwait 6 polls\\nonscreen\\n' "$1"; }
PAGE='waitfor play\nwait 20\nkey 59 2\nwaitfor menu Save game\nwait 4 polls\nonscreen\n'
KB="input_keyboard 1\n" PAD="input_keyboard 0\n"
NEW='key end 2\nwait 6 polls\nkey 77 2\nwaitfor cursor New save\nkey enter 2\nwait 6 polls\n'
T=(--load Anon1 --tick 60 --exit)
OUTSIDE=(--load "$(engine_path "$SAVES/Anon1.LBA")" --tick 60 --exit)
BACK='waitfor play\nonscreen\nstatus\n'

run open two 1 "$PAGE$(k down)$(k down)$(k down)exit\n" "${T[@]}"
run open_new pearl 1 "${PAGE}exit\n" "${OUTSIDE[@]}"
run esc two 1 "${PAGE}key esc 2\n$BACK" "${T[@]}"
run typed two 1 "$KB$PAGE$NEW$(type abc)key enter 2\n$BACK" "${T[@]}" --dump-state "$(engine_path "$tmp/typed.json")"
# today's list opens on Anon1; New save is after Pearl
run typed_today two 0 "${KB}waitfor play\nwait 20\nkey 59 2\nwait 60 polls\nkey down 2\nwait 60 polls\nkey down 2\nwait 60 polls\nkey enter 2\nwait 60 polls\n$(type abc)key enter 2\n" \
    "${T[@]}" --dump-state "$(engine_path "$tmp/typed_today.json")"
run overlap two 1 "$KB$PAGE${NEW}key 225 40\nwait 3 polls\nkey 5 20\nwait 5 polls\nkey 4 20\nwait 50 polls\nkey 6 2\nwait 6 polls\nkey enter 2\n$BACK" "${T[@]}"
run cancel two 1 "$KB$PAGE$NEW$(type abc)key esc 2\nwait 6 polls\nonscreen\nkey esc 2\n$BACK" "${T[@]}"
run taken two 1 "$KB$PAGE${NEW}key enter 2\nwait 6 polls\n$(type pearl)key enter 2\nwait 6 polls\n$(type s)key 42 2\nwait 6 polls\nkey enter 2\nwait 6 polls\nexit\n" "${T[@]}"
run hidden two 1 "$KB$PAGE$NEW$(type "my current")key enter 2\nwait 6 polls\nexit\n" "${T[@]}"
run pad two 1 "$PAD$PAGE${NEW}$BACK" "${T[@]}"
run over_no two 1 "${PAGE}key down 2\nwait 6 polls\nkey down 2\nwaitfor cursor Pearl\nkey enter 2\nwait 6 polls\nkey enter 2\nwait 6 polls\nkey enter 2\nwait 6 polls\nkey esc 2\nwait 6 polls\nonscreen\nexit\n" "${T[@]}"
YES='key enter 2\nwait 6 polls\nkey down 2\nwait 6 polls\nkey enter 2\n'
run over two 1 "$KB${PAGE}key down 2\nwait 6 polls\nkey down 2\nwaitfor cursor Pearl\n$YES$BACK" "${T[@]}"
run over_auto auto 1 "$KB${PAGE}key down 2\nwait 6 polls\nkey down 2\nwait 6 polls\n$YES$BACK" "${T[@]}"
run menu two 1 "${PAD}waitfor play\nwait 20\nkey esc 2\nwaitfor title\nkey down 2\nwait 4 polls\nkey down 2\nwait 4 polls\nkey down 2\nwaitfor cursor Save Game\n\
key enter 2\nwaitfor menu Save game\nkey down 2\nwait 6 polls\nkey down 2\nwaitfor cursor Pearl\n${YES}waitfor menu Game menu\nonscreen\nkey enter 2\nwaitfor menu Save game\nonscreen\n\
key esc 2\nwaitfor menu Game menu\nkey esc 2\nwaitfor play\n" "${T[@]}"
# not asked: it opens on the save being played, and Save, Enter, Load, Enter saves over it and is back
run quick two 1 "menu_ask_overwrite 0\n$KB${PAGE}key enter 2\n${BACK}wait 20\nkey 60 2\nwaitfor menu Load game\nwait 4 polls\nonscreen\nkey enter 2\n$BACK" "${T[@]}"
# the first save of all: Load Game is on the menu it goes back to
run first none 1 "${PAD}waitfor play\nwait 20\nkey esc 2\nwaitfor title\nkey up 2\nwait 4 polls\nkey up 2\nwait 4 polls\nkey up 2\nwaitfor cursor Save Game\n\
key enter 2\nwaitfor menu Save game\nkey enter 2\nwaitfor menu Game menu\nkey up 2\nwait 6 polls\nonscreen\nexit\n" "${OUTSIDE[@]}"
LOCKS=0
if [ "$(id -u)" != 0 ] && [ -z "${WINDIR:-}" ]; then
    LOCKS=1
    AFTER='wait 10 polls\nonscreen\nkey up 2\nwait 6 polls\nexit\n'
    run locked_over locked 1 "$KB${PAGE}key down 2\nwait 6 polls\nkey down 2\nwaitfor cursor Pearl\n$YES$AFTER" "${T[@]}"
    run locked_new locked 1 "$PAD$PAGE$NEW$AFTER" "${T[@]}"
    run readonly_over readonly_file 1 "$KB${PAGE}key down 2\nwait 6 polls\nkey down 2\nwaitfor cursor Pearl\n$YES$AFTER" "${T[@]}"
fi
wait
for n in "${RUNS[@]}"; do
    [ "$(cat "$tmp/$n.rc" 2>/dev/null)" = 0 ] || fail "$n: the run failed: $(tail -2 "$tmp/$n.err")"
    ! grep '\[INFO\] menu: problem' "$tmp/$n/adeline.log" || fail "$n: the menu traced a problem"
    [ ! -e "$tmp/$n/save/saving.tmp" ] || fail "$n: the temporary file was left behind"
done
cursors() { sed -n 's/^\[control\] onscreen: .*cursor //p' "$tmp/$1.out" | paste -sd, -; }
screens() { sed -n 's/^\[control\] onscreen: //p' "$tmp/$1.out" | paste -sd'|' -; }
traced() { grep -q "\[INFO\] menu: $2" "$tmp/$1/adeline.log"; }
# the files that came, went or changed, but for the current save, which play writes by itself
changed() {
    diff "$tmp/$1.before" "$tmp/$1.after" | sed -n 's/^[<>] [^ ]* //p' | grep -vx current.lba | sort -u | paste -sd, -
}
name_in() { python3 -c 'import sys; b = open(sys.argv[1], "rb").read(); print(b[5:b.index(b"\0", 5)].decode("cp850"))' "$1"; }
cube_in() { python3 -c 'import struct, sys; print(struct.unpack("<i", open(sys.argv[1], "rb").read(5)[1:])[0])' "$1"; }

# --- 1. the rows -------------------------------------------------------------------------------
[ "$(cursors open)" = "New save,Anon1,Pearl,New save" ] || fail "the rows: $(cursors open)"
[ "$(cursors open_new)" = "New save" ] || fail "with a save that is not in the folder it opens on: $(cursors open_new)"

# --- 2. a typed name ---------------------------------------------------------------------------
[ "$(changed typed)" = abc.LBA ] && [ "$(name_in "$tmp/typed/save/abc.LBA")" = abc ] || fail "typing abc changed: $(changed typed)"
[ "$(changed typed_today)" = abc.LBA ] || fail "today's screen, typing abc, changed: $(changed typed_today)"
cmp "$tmp/typed/save/abc.LBA" "$tmp/typed_today/save/abc.LBA" || fail "the page's save is not the one today's screen writes"
[ "$(changed overlap)" = BAc.LBA ] || fail "Shift with b and a overlapping, then c, changed: $(changed overlap)"
[ -z "$(changed cancel)" ] && [ "$(cursors cancel)" = "New save,New save" ] || fail "Esc while typing: $(screens cancel), changed: $(changed cancel)"
[ "$(grep -c 'menu: name refused' "$tmp/taken/adeline.log")" = 3 ] && [ -z "$(changed taken)" ] \
    || fail "an empty name, or one another save has, was not refused, or changed: $(changed taken)"
traced taken 'say That name is taken' || fail "nothing says a name is taken"
traced hidden 'name refused' && [ -z "$(changed hidden)" ] || fail "a name the lists would leave out was taken: $(changed hidden)"

# --- 3. an automatic name ----------------------------------------------------------------------
case "$(changed pad)" in
*,* | '') fail "New save without a keyboard changed: $(changed pad)" ;;
*" - "[0-9][0-9][0-9][0-9]-*.LBA) ;;
*) fail "New save without a keyboard was named: $(changed pad)" ;;
esac

# --- 4. saving over ----------------------------------------------------------------------------
traced over_no 'ask save over' && traced over_no 'answer no$' && traced over_no 'answer no (esc)' \
    || fail "saving over does not start on No, or Esc is not No"
[ -z "$(changed over_no)" ] || fail "No wrote: $(changed over_no)"
[ "$(changed over)" = Pearl.LBA ] || fail "saving over Pearl changed: $(changed over)"
[ "$(name_in "$tmp/over/save/Pearl.LBA")" = "$(name_in "$SAVES/Pearl.LBA")" ] || fail "saving over Pearl changed its name"
[ "$(cube_in "$tmp/over/save/Pearl.LBA")" = 42 ] || fail "Pearl does not hold the game that was saved over it"
[ ! -e "$tmp/over_auto/save/$AUTO.LBA" ] || fail "an automatic name was not made afresh"
[ "$(find "$tmp/over_auto/save" -maxdepth 1 -name '* - 20*.LBA' | wc -l)" -eq 1 ] || fail "over an automatic name: $(changed over_auto)"
cmp "$SAVES/Anon1.LBA" "$tmp/over_auto/save/Anon1.LBA" || fail "saving over one save touched another"

[ "$(changed quick)" = Anon1.LBA ] || fail "saving over without asking changed: $(changed quick)"
! traced quick 'ask ' || fail "saving over asked with menu_ask_overwrite off"
traced quick 'open page=Load game' && [ "$(cursors quick | cut -d, -f1)" = Anon1 ] \
    && screens quick | grep -q 'menu Load game, cursor Anon1' && traced quick 'load .*Anon1.LBA' \
    || fail "Save, Enter, Load, Enter went by: $(screens quick)"

# --- 5. a save that fails ----------------------------------------------------------------------
if [ $LOCKS = 1 ]; then
    for n in locked_over locked_new readonly_over; do
        traced "$n" 'save failed' && traced "$n" 'say Save failed' || fail "$n: nothing says the save failed"
        [ -z "$(changed "$n")" ] || fail "$n: changed: $(changed "$n")"
        screens "$n" | grep -q 'menu Save game, cursor [^|]*$' || fail "$n: the page did not stay up: $(screens "$n")"
    done
fi

# --- 6. after it -------------------------------------------------------------------------------
[ "$(screens menu)" = "menu Game menu, cursor Save Game|menu Save game, cursor New save" ] || fail "from the game menu: $(screens menu)"
traced menu 'say Game saved' && [ "$(changed menu)" = Pearl.LBA ] || fail "from the game menu it changed: $(changed menu)"
[ "$(cursors first)" = "Load Game" ] || fail "after the first save, above Save Game is: $(cursors first)"
! traced menu reel || fail "a save turned the menu's clock back"
[ "$(screens esc | sed 's/.*|//')" = play ] && [ -z "$(changed esc)" ] || fail "Esc: $(screens esc), changed: $(changed esc)"
[ "$(screens typed | sed 's/.*|//')" = play ] || fail "after a save by the Save key: $(screens typed)"
python3 - "$tmp/typed.json" "$tmp/typed_today.json" <<'PY' || fail "the game after a save is not the one after today's screen"
import json, sys
a, b = (json.load(open(p)) for p in sys.argv[1:3])
bad = [k for k in ("tick", "timer_ref_hr", "scene", "hero", "camera", "inventory", "actors", "vars", "vars_cube") if a[k] != b[k]]
if bad:
    sys.exit("they differ in: " + " ".join(bad))
PY

pass "every save listed, a typed name writes today's file, saving over asks and keeps or renews the name, a failed save touches nothing"
