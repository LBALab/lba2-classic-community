#!/usr/bin/env bash
# What a run says about its screenshots is what is on disk (#669). The console's reply only
# says a picture was asked for, "Screenshot saved" that the file is there, and a run whose
# picture was never written fails and names it.
#
#   1. Asked for on the run's last tick, or right before `exit`: the picture is taken first.
#   2. Two in one tick: only one can wait, so the first is reported lost.
#   3. A folder that does not exist, from the console and from --screenshot, and a
#      --screenshot whose tick an `exit` came before.
#   4. In a menu, which the game's loop never gets round to before the run ends.
#   5. A --screenshot path too long to hold is refused, not cut to another name.
# Tier: small
TESTNAME=screenshot_report
. "$(dirname "$0")/lib.sh"
precheck
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT
out="$(engine_path "$tmp")"

# run <name> <args...>: the runs share nothing, so they go together.
run() {
    local n=$1
    shift
    mkdir -p "$tmp/user-$n"
    { ctl --user-dir "$out/user-$n" --load "$(engine_path "$SAVE")" "$@" >"$tmp/$n.out" 2>"$tmp/$n.err"
      echo $? >"$tmp/$n.rc"; } &
}

# reply <name> <picture>: the console's reply to `screenshot`, which claims no file.
reply() { grep -qF "[control] Screenshot (no console): $out/$2 (queued)" "$tmp/$1.out" \
    || fail "$1: no reply that $2 is queued: $(grep -m1 -F "$2" "$tmp/$1.out")"; }
# saved <name> <picture>: said to be saved, and there.
saved() {
    grep -qF "Screenshot saved: $out/$2" "$tmp/$1.err" || fail "$1: $2 was never said to be saved"
    [ -s "$tmp/$2" ] || fail "$1: $2 is not on disk"
}
# lost <name> <picture> [why]: not there, said so on the way and once more as the run failed.
lost() {
    [ ! -e "$tmp/$2" ] || fail "$1: $2 is on disk"
    grep -qF "Error: Failed to save screenshot to $out/$2${3:+ ($3)}" "$tmp/$1.err" \
        || fail "$1: nothing says $2 was not saved"
    grep -qF "[control] 1 screenshot(s) asked for and not written, the first $out/$2" "$tmp/$1.err" \
        || fail "$1: the run does not name $2 as it ends"
}
passes() { [ "$(cat "$tmp/$1.rc")" = 0 ] || fail "$1: exit $(cat "$tmp/$1.rc")"; }
fails() { [ "$(cat "$tmp/$1.rc")" != 0 ] || fail "$1: exit 0 with a picture missing"; }

printf 'wait 2\nkey esc 3\nwaitfor title\nscreenshot %s/menu.png\nexit\n' "$out" >"$tmp/menu.cfg"
# Longer than any path the engine holds: ADELINE_MAX_PATH, 1024.
long="$(printf 'x%.0s' $(seq 1 1100)).png"

run play --exec-at 2 "screenshot $out/play.png" --tick 5 --exit
run last --exec-at 5 "screenshot $out/last.png" --tick 5 --exit
run exit --exec-at 2 "screenshot $out/exit.png; exit" --tick 5 --exit
run two --exec-at 2 "screenshot $out/one.png; screenshot $out/two.png" --tick 5 --exit
run folder --exec-at 2 "screenshot $out/none/a.png" --tick 5 --exit
run flag --tick 2 --screenshot "$out/none/b.png" --exit
run early --exec-at 2 exit --tick 5 --screenshot "$out/early.png" --exit
run menu --exec-file "$out/menu.cfg" --tick 60 --exit
run long --tick 2 --screenshot "$out/$long" --exit
wait

for n in play last exit; do reply $n $n.png; saved $n $n.png; passes $n; done
reply two one.png
lost two one.png "another took its place"
saved two two.png
fails two
reply folder none/a.png
lost folder none/a.png
fails folder
lost flag none/b.png
fails flag
lost early early.png "the run ended first"
fails early
reply menu menu.png
lost menu menu.png "the run ended first"
fails menu
[ "$(cat "$tmp/long.rc")" = 2 ] || fail "long: exit $(cat "$tmp/long.rc"), not refused"
for cut in "$tmp"/xxx*; do
    [ -e "$cut" ] && fail "long: written under a name cut short"
done

pass "a picture is there when it is said to be, and a run without one it was asked for fails"
