#!/usr/bin/env bash
# Save files that are empty, cut short or no save at all, in the save folder: the menus come up,
# and such a save is turned down while the game being played is still there.
#
#   1. With an empty file, a 3-byte one and one whose name never ends beside a good save, the title
#      comes up on either menu and the good save loads. A save cut in half is in the list; Enter on
#      it is refused and the list stays.
#   2. Resume Game with a current save cut in half is refused, and the menu stays.
#   3. --load of it fails; the console's `load` in play turns it down and play goes on; listsaves
#      says which files are no saves.
#   4. A file only refused inside the load itself (--save-load-test skips the check) starts its scene
#      afresh and does not crash.
#   5. The game started with such a save as its argument comes up on the title, and Resume Game's
#      save is not written over.
#   6. A recording whose starting state is damaged is not played into the game in progress.
# Tier: small
TESTNAME=damaged_saves
. "$(dirname "$0")/lib.sh"
precheck
software_renderer
export LC_ALL=C
SAVES="$REPO/tests/savegame/corpus/saves/steam_classic_2023"
[ -f "$SAVES/Pearl.LBA" ] || skip "fixture save missing: $SAVES/Pearl.LBA"
LBA2_TEST_SAVE="$SAVES/Anon1.LBA"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

half() { head -c $(($(wc -c <"$1") / 2)) "$1" >"$2"; }

# boot <name> <script> <args...>: a run over a folder of good and bad saves
boot() {
    local d="$tmp/$1" name=$1
    mkdir -p "$d"
    seed_menu_save_dir "$d" returning
    : >"$d/save/empty.lba"
    printf 'abc' >"$d/save/short.lba"
    head -c 200000 /dev/zero | tr '\0' 'x' >"$d/save/noend.lba"
    half "$SAVES/Pearl.LBA" "$d/save/Pearl.lba"
    case "$name" in resume*) half "$SAVES/Anon1.LBA" "$d/save/current.lba" ;; esac
    printf '%b' "$2" >"$tmp/$name.cfg"
    shift 2
    ctl --user-dir "$(engine_path "$d")" --language English --resolution 640x480 --fixed-dt 16 \
        --exec-file "$(engine_path "$tmp/$name.cfg")" "$@" >"$tmp/$name.out" 2>"$tmp/$name.err" </dev/null
    echo $? >"$tmp/$name.rc"
}
rc() { cat "$tmp/$1.rc" 2>/dev/null; }
refused() { grep -q 'is cut short or damaged and cannot be loaded' "$tmp/$1/adeline.log"; }

for sys in 0 1; do
    M="menu_system $sys\nwaitfor title\n"
    # The list holds Anon1, then Pearl: Enter on Pearl is refused, Up and Enter loads. Today's
    # opens on the first save, the new menu's page on the last.
    pearl='key down 2\nwait 60 polls\n'
    [ $sys = 1 ] && pearl=''
    boot "load$sys" "${M}key down 2\nwait 6 polls\nkey down 2\nwaitfor cursor Load Game\nkey enter 2\nwait 60 polls\n\
${pearl}key enter 2\nwait 60 polls\nonscreen\nkey up 2\nwait 60 polls\nkey enter 2\nwaitfor play\nstatus\n" \
        --boot title --tick 20 --exit &
    boot "resume$sys" "${M}waitfor cursor Resume Game\nkey enter 2\nwait 60 polls\nonscreen\nexit\n" --boot title --tick 20 --exit &
done
boot flag '' --load Pearl --tick 5 --exit &
boot console 'listsaves\nload Pearl\nwait 5\nstatus\n' --load Anon1 --tick 40 --exit &
half "$SAVES/Pearl.LBA" "$tmp/half.lba"

# No harness flag here: the harness has its own way in, and it is the player's that is meant.
mkdir -p "$tmp/arg"
seed_menu_save_dir "$tmp/arg" returning
cp "$SAVES/Anon1.LBA" "$tmp/arg/save/current.lba"
SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy timeout 30 "$LBA2_BIN" "$(engine_path "$tmp/half.lba")" \
    --user-dir "$(engine_path "$tmp/arg")" --language English >/dev/null 2>&1 </dev/null &
arg_pid=$!

(
    boot rec "rec start $(engine_path "$tmp/good.rec")\nwait 20\nrec stop\nwait 5\n" --load Anon1 --tick 60 --exit
    # The snapshot in it opens with a version byte, the cube and the name "rec": no cube is -1.
    python3 - "$tmp/good.rec" "$tmp/bad.rec" <<'PY'
import re, sys
b = bytearray(open(sys.argv[1], "rb").read())
m = re.search(rb"[\x24\xa4]..\0\0rec\0", b, re.S)
b[m.start() + 1:m.start() + 5] = b"\xff" * 4
open(sys.argv[2], "wb").write(b)
PY
    boot play "wait 5\nrec play $(engine_path "$tmp/bad.rec")\nwait 30\nstatus\n" --load Anon1 --tick 60 --exit
) &
boot late '' --save-load-test "$(engine_path "$tmp/half.lba")" &
for _ in $(seq 1 100); do
    grep -q 'cannot be loaded\|starts afresh' "$tmp/arg/adeline.log" 2>/dev/null && break
    sleep 0.2
done
kill "$arg_pid" 2>/dev/null
wait

for sys in 0 1; do
    [ "$(rc load$sys)" = 0 ] || fail "menu_system $sys: the load run failed: $(tail -2 "$tmp/load$sys.err")"
    refused load$sys || fail "menu_system $sys: Enter on the cut save was not refused"
    grep -q 'Cube: 42' "$tmp/load$sys.out" || fail "menu_system $sys: the good save did not load after it"
    [ "$(rc resume$sys)" = 0 ] || fail "menu_system $sys: the resume run failed: $(tail -2 "$tmp/resume$sys.err")"
    refused resume$sys || fail "menu_system $sys: Resume Game on a cut save was not refused"
    grep -q 'onscreen: .*cursor Resume Game' "$tmp/resume$sys.out" \
        || fail "menu_system $sys: not back on the menu: $(grep onscreen "$tmp/resume$sys.out")"
done

[ "$(rc flag)" != 0 ] && grep -q 'cut short or damaged, not loaded' "$tmp/flag.err" || fail "--load took a cut save"
[ "$(rc console)" = 0 ] || fail "the console run failed: $(tail -2 "$tmp/console.err")"
grep -q 'Save cut short or damaged, not loaded: Pearl' "$tmp/console.out" "$tmp/console/adeline.log" || fail "load took a cut save"
grep -q 'Cube: 42' "$tmp/console.out" || fail "play did not go on after a refused load"
for f in empty short noend; do
    grep -q "$f.lba (damaged)" "$tmp/console.out" "$tmp/console/adeline.log" || fail "listsaves does not mark $f.lba"
done

[ "$(rc late)" = 0 ] && grep -q 'stage=after_loadgame flagload=-2' "$tmp/late.out" && grep -q 'stage=done' "$tmp/late.out" \
    || fail "a save refused inside the load: rc $(rc late), $(tail -1 "$tmp/late.out")"

refused arg || fail "the cut save given as an argument was not refused"
cmp -s "$SAVES/Anon1.LBA" "$tmp/arg/save/current.lba" || fail "it was refused, and the current save written over"

[ "$(rc play)" = 0 ] || fail "the run with the damaged recording failed: $(tail -2 "$tmp/play.err")"
grep -q 'the starting state of .* is damaged; not playing it' "$tmp/play.err" || fail "a recording with a damaged start was played"

pass "empty, cut and endless saves are turned down in both menus, by --load, by the console, as an argument and in a recording"
