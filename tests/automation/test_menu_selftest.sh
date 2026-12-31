#!/usr/bin/env bash
# The new menu's self test, run in the engine (console `menu_selftest`, SOURCES/OPTIONS/
# OPTIONS_SELFTEST.CPP, docs/plan/MENU_PLAN.md Testing points 5 and 6). It opens every page itself,
# so a new row or page is covered without a change here.
#
#   1. layout, at a size of each kind: every page, row and value in the six Text languages and both
#      fonts keeps the layout's rules. Text fits its row, one cursor, rows share their edges and
#      pitch, the help and the legend fit their window, a key name fits its chip and is under its head, all is translated.
#   2. keys, in the one column and wide: Enter and Esc from the hub down, every setting stepped away
#      and back, a dimmed row takes no key. A key or button another action has is swapped as the
#      question's answer says, in every place of Keys and buttons. A pad alone clears them all and
#      still gets out and in. Every value of More options steps, stops at its ends and goes back.
#   3. pointer, in the one column and wide: the same by the mouse alone, then by a finger. Rows,
#      arrows, sliders, chips, answers, the scroll bar, and the corner's and the legend's Back.
#
# A named save is there to list (more than the page holds for the pointer), and four of the runs have a pad connected, whose button names and
# stick rows then show.
#
# Each run must report its size and a count, so a run that did not happen is not a pass.
# Tier: medium
TESTNAME=menu_selftest
. "$(dirname "$0")/lib.sh"
precheck
export LC_ALL=C # the log holds the game font's CP850 too; every match here is by bytes

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
DIR="$(mktemp -d "${TMPDIR:-/tmp}/menu_selftest.XXXXXX")"
trap 'rm -rf "$DIR"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# run <layout|keys|pointer> <resolution> <pad>: with a user folder of its own, so the runs go side by side.
run() {
    local dir="$DIR/$1-$2"
    mkdir -p "$dir/save"
    cp "$SAVE" "$dir/save/"
    if [ "$1" = pointer ]; then
        for n in 1 2 3 4 5 6 7 8 9; do cp "$SAVE" "$dir/save/Copy$n.LBA"; done
    fi
    LBA2_USER_DIR="$(engine_path "$dir")" timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless --no-autosave \
        --language English --resolution "$2" --vsync on ${NO_PACE[@]+"${NO_PACE[@]}"} \
        --load "$(engine_path "$SAVE")" --exec-at 60 "devices pad $3; devices mouse present; menu_selftest $1; key 61 3" \
        --fixed-dt 16 --tick 200 --exit >"$dir/out.txt" 2>&1
}
RUNS="layout:640x480:none layout:1024x768:nintendo layout:1280x720:playstation layout:1920x1080:none keys:640x480:none keys:1920x1080:nintendo pointer:640x480:none pointer:1280x720:xbox"
pids=()
for r in $RUNS; do
    IFS=: read -r test size pad <<<"$r"
    run "$test" "$size" "$pad" &
    pids+=($!)
done
bad=0
for pid in "${pids[@]}"; do wait "$pid" || bad=$((bad + 1)); done
[ "$bad" -eq 0 ] || fail "$bad of the runs returned non-zero"

checks=0
for r in $RUNS; do
    IFS=: read -r test size pad <<<"$r"
    log="$DIR/$test-$size/adeline.log"
    line=$(sed -n "s/^\[INFO\] menu_selftest: $test at $size: //p" "$log")
    [ -n "$line" ] || fail "$test at $size did not report: $(grep '^\[INFO\] menu_selftest' "$log" | tail -1)"
    if [ "${line#*, }" != "0 problems" ]; then
        grep '^\[INFO\] menu_selftest: problem' "$log" | head -20
        fail "$test at $size: $line"
    fi
    [ "${line%% *}" -gt 100 ] || fail "$test at $size made only ${line%% *} checks"
    checks=$((checks + ${line%% *}))
done
pass "the menu keeps its layout's rules at four sizes in six languages and two fonts, and its keys and pointer go where they say ($checks checks)"
