#!/usr/bin/env bash
# A recording carries which of a pad and a mouse was connected, so a replay's menu has the
# session's rows.
#
# Controls and camera dims the stick's rows without a pad and has none for a mouse that is not
# there. Neither is input, so no poll holds it: a session that set Stick speed, replayed on a
# machine with no pad, met a dimmed row that took no key, and one replayed where there is no
# mouse counted its Downs over other rows.
#
#   1. The header half: pad and mouse are set before `rec start`, so only input.present= says
#      so. The replaying run has neither, and sets what the session set. The same the other way
#      round: a session without them, replayed where both are.
#   2. The stream half: a pad comes and goes ten times over a session, either side of the sync
#      markers (one every 64 polls), and the replay stays in step.
# Tier: medium
TESTNAME=record_present
. "$(dirname "$0")/lib.sh"
precheck
need_save
command -v python3 >/dev/null 2>&1 || skip "no python3 (needed to read a recording back)"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT
LOG="$(user_dir)/adeline.log"
BOTH="devices pad xbox; devices mouse present" NEITHER="devices pad none; devices mouse none"
START="menutrace 1; menu_system 1; cam_follow 1"
sets() { sed -n 's/^\[INFO\] menu: set //p' "$LOG" | paste -sd, -; }

# The same keys by count, not by row, so that the rows there decide what they reach: Options,
# four Downs' worth to Controls and camera, then up from its first row to the last ones.
KEYS="key 61 3"
at=60
for k in down down down enter up enter up enter up enter up enter esc esc; do
    KEYS="$KEYS; key $k 2 $at"
    at=$((at + 30))
done

record() { # record <name> <what is connected>
    rm -f "$LOG"
    ctl --fixed-dt 16 --load "$LBA2_TEST_SAVE" --exec "$START; $2" --exec-at 10 "rec start $tmp/$1.rec" \
        --exec-at 20 "$KEYS" --tick 120 --exit >"$tmp/$1.out" 2>&1 || fail "$1: recording run exited non-zero ($?)"
    [ -s "$tmp/$1.rec" ] || fail "$1: no recording written"
    sets >"$tmp/$1.sets"
}
replay() { # replay <name> <what is connected>
    rm -f "$LOG"
    ctl --fixed-dt 16 --load "$LBA2_TEST_SAVE" --replay "$tmp/$1.rec" --exec "$START; $2" \
        --tick 300 --exit >"$tmp/$1.rout" 2>&1 || fail "$1: replay run exited non-zero ($?)"
    grep -q 'first hash mismatch -1' "$tmp/$1.rout" ||
        fail "$1: $(grep -m1 'replay ended' "$tmp/$1.rout" || echo 'the replay said nothing')"
}
header() { head -c 4096 "$tmp/$1.rec" | LC_ALL=C tr -d '\0' | LC_ALL=C sed -n 's/^input\.present=//p'; }

record with "$BOTH"
[ "$(header with)" = 3 ] || fail "the header says input.present=$(header with), want 3 (pad and mouse)"
[ "$(cat "$tmp/with.sets")" = "stick_speed=6,stick_invert=Up/down,mouse_speed=5,mouse_invert=Up/down" ] ||
    fail "the session with both set '$(cat "$tmp/with.sets")'"
replay with "$NEITHER"
[ "$(sets)" = "$(cat "$tmp/with.sets")" ] ||
    fail "replayed with neither, it set '$(sets)', want '$(cat "$tmp/with.sets")'"

record without "$NEITHER"
[ "$(header without)" = 0 ] || fail "the header says input.present=$(header without), want 0"
[ "$(cat "$tmp/without.sets")" != "$(cat "$tmp/with.sets")" ] ||
    fail "the session with neither set the same rows, so this measures nothing"
replay without "$BOTH"
[ "$(sets)" = "$(cat "$tmp/without.sets")" ] ||
    fail "replayed with both, it set '$(sets)', want '$(cat "$tmp/without.sets")'"

flips=()
for i in 1 2 3 4 5; do
    flips+=(--exec-at $((i * 30)) "devices pad xbox" --exec-at $((i * 30 + 13)) "devices pad none")
done
ctl --fixed-dt 16 --load "$LBA2_TEST_SAVE" --record "$tmp/flips.rec" "${flips[@]}" --tick 200 --exit \
    >/dev/null 2>&1 || fail "flips: recording run exited non-zero ($?)"
got="$(python3 "$REPO/scripts/dev/dump_recording.py" "$tmp/flips.rec" device | grep -c 'connected @poll')"
[ "$got" -ge 10 ] || fail "flips: the stream carries $got changes, the pad came and went 10 times"
replay flips "$NEITHER"

pass "pad and mouse carried in the header and in the stream, over what the replaying machine has"
