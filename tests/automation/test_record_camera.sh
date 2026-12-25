#!/usr/bin/env bash
# A recording's camera replays: what it remembers between two frames is in no savegame, so
# the file carries it (`state.camera=`), and the settings it runs under are in place before
# the load that reads them (issue #642).
#
# Every replay here runs in a folder of its own, whose settings are the engine's defaults,
# because that is what somebody who is sent a recording has: the Auto camera is off by
# default, so a session played with it on replays only on the recording's settings.
#
# The world hash is asserted along with the view hash, and apart from it: all of this is the
# view's, and a run where the two differ together has lost something else.
# Tier: big
TESTNAME="record_camera"
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "no python3 (needed to edit a recording and take its savegame out)"

# The camera fixtures' save: island 6 cube 97, an exterior.
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Wannies fragment.LBA"
[ -f "$SAVE" ] || skip "fixture missing: $SAVE"

# Between the camera and this spot there is scenery, so the hero standing on it is hidden: the
# search tilts the view to see him, and the camera is recentred for him once.
BEHIND="9269 2701 24081 60"

work="$(mktemp -d)"
trap 'rm -rf "$work"; _lib_cleanup' EXIT

# rec_session <label> <save> <first-tick commands> [engine args...] -- a session that begins
# a recording at tick 120 and walks in it. REC is the file.
rec_session() {
    local label="$1" save="$2" execs="$3"
    shift 3
    LBA2_USER_DIR="$work/$label" ctl --load "$save" --exec "skipmodals 1; $execs" "$@" \
        --exec-at 120 "rec start $label.rec" --exec-at 150 "key up 100" --exec-at 320 "rec stop" \
        --tick 340 --exit >"$work/$label.out" 2>&1 ||
        fail "$label: the recording run exited non-zero ($?): hang or crash"
    REC="$work/$label/recordings/$label.rec"
    [ -s "$REC" ] || fail "$label: no recording written to $REC"
}

# play <label> <recording> [engine args...] -- replay it in a fresh folder. HASH, WORLD and
# VIEW are the first ticks the three hashes differ on, -1 for none.
play() {
    local label="$1" file="$2"
    shift 2
    rm -rf "$work/replay"
    LBA2_USER_DIR="$work/replay" ctl --fixed-dt 16 --replay "$file" --exec "skipmodals 1" "$@" \
        --tick 400 --exit >"$work/$label.replay" 2>&1 ||
        fail "$label: the replay exited non-zero ($?): hang or crash"
    HASH="$(sed -n 's/.*replay ended.*first hash mismatch \(-*[0-9]*\).*/\1/p' "$work/$label.replay" | head -1)"
    WORLD="$(sed -n 's/.*first world mismatch \(-*[0-9]*\).*/\1/p' "$work/$label.replay" | head -1)"
    VIEW="$(sed -n 's/.*first view mismatch \(-*[0-9]*\).*/\1/p' "$work/$label.replay" | head -1)"
    [ -n "$HASH" ] && [ -n "$WORLD" ] && [ -n "$VIEW" ] ||
        fail "$label: the replay gave no verdict: $(grep -m1 '\[rec\]' "$work/$label.replay" || echo 'it said nothing')"
}

clean() { # clean <label> <recording> [engine args...]
    play "$@"
    [ "$HASH $WORLD $VIEW" = "-1 -1 -1" ] ||
        fail "$1: the replay differs from tick $HASH (world $WORLD, view $VIEW): $(
            grep -m1 -E 'state differs|tick [0-9]+ differs' "$work/$1.replay" || echo 'no field named')"
}

# without_camera <recording> <out> -- the same recording as an older engine would have written
# it, by giving the line a name no build knows.
without_camera() {
    python3 - "$1" "$2" <<'PY'
import sys
data = open(sys.argv[1], "rb").read()
end = data.index(b"\n\n")
head = data[:end + 2]
if head.count(b"\nstate.camera=") != 1:
    sys.exit(1)
open(sys.argv[2], "wb").write(head.replace(b"\nstate.camera=", b"\nstate.xxxxxx=") + data[end + 2:])
PY
}

# --- the Auto camera, moved by the player -------------------------------------------------
rec_session orbit "$SAVE" "cam_follow 1" --exec-at 40 "camnudge 6 2 40"
clean orbit "$REC"

# The control: without the line the zoom, the aim and the rest are the replay's own, and the
# view of the same file parts from the recording. The world does not. An older recording is this
# file, so it is also what the reader makes of one: it replays, to its end.
without_camera "$REC" "$work/older.rec" || fail "orbit: the recording has no state.camera line"
play older "$work/older.rec"
[ "$WORLD" = "-1" ] || fail "older: the world differs at tick $WORLD, and only the view can"
[ "$VIEW" != "-1" ] ||
    fail "older: the recording replays without state.camera, so this scene does not show what the line is for"

# --- the classic camera, with the hero behind the scenery ----------------------------------
#
# From a savegame made there, which a recording made there carries: the session has recentred
# for the hidden hero once by the time the recording begins, and does not again. A replay that
# has yet to do so recentres after its load, and the search tilts a view it has tilted already.
rec_session there "$SAVE" "cam_follow 0" --exec-at 20 "teleport $BEHIND"
python3 "$REPO/scripts/dev/dump_recording.py" "$REC" saves >/dev/null ||
    fail "hidden: could not take the savegame out of $REC"
START="${REC%.rec}.start.lba"
[ -s "$START" ] || fail "hidden: no start savegame beside $REC"

rec_session hidden "$START" "cam_follow 0" --exec-at 5 "key right 30"
clean hidden "$REC"

# --- the settings, at the load a recording from the command line begins at ------------------
#
# Loaded with the hero already behind the scenery. The Auto camera has its own way to clear
# the view and leaves the search out; loaded under the player's settings the search runs, and
# writes a pitch over the savegame's before the recording's settings arrive.
mkdir -p "$work/boot"
printf 'FollowCamera=1\n' >"$work/boot/lba2.cfg"
LBA2_USER_DIR="$work/boot" ctl --fixed-dt 16 --load "$START" --record "$work/boot.rec" \
    --exec "skipmodals 1" --tick 120 --exit >"$work/boot.out" 2>&1 ||
    fail "boot: the recording run exited non-zero ($?): hang or crash"
clean boot "$work/boot.rec"
# Named on the command line, it is the same load and needs the same settings.
clean boot-load "$work/boot.rec" --load "$START"

pass "the camera replays from its first tick, with the Auto camera and without, from a session and from the command line"
