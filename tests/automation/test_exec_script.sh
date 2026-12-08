#!/usr/bin/env bash
# Console scripts in the engine: autoexec.cfg, --exec-file, exec and wait.
#
#   1. Order: autoexec.cfg, then --exec-file, then --exec, all at the first tick; a nested exec's
#      lines run in front of the rest, a wait pauses the script holding it, and a waiting script
#      resumes ahead of an --exec-at due on the same tick. --no-autoexec leaves autoexec.cfg out.
#   2. autoexec.cfg's settings last for the run: lba2.cfg is byte-identical to a run without it,
#      for a cvar a settings table owns and for `vsync`, which saves at once. The same commands
#      from --exec do save, so the comparison can fail; and a value the run sets afterwards is
#      the player's and is saved.
#      An `exit` from autoexec.cfg still saves what the player changed before it.
#   3. A script still waiting when the run ends fails it, and so does one the console refused;
#      a missing --exec-file refuses the run.
#   4. A replay does not run autoexec.cfg: the recording already holds the lines it ran, as
#      `runonly`, so replaying it into a folder with no autoexec.cfg saves none of them.
#   5. The attract reel (--demo, DemoSlide) does not spend autoexec.cfg.
# Tier: medium
TESTNAME=exec_script
. "$(dirname "$0")/lib.sh"
precheck
need_save

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# run <name> <autoexec text or ""> <args...>: a run in its own user folder; stdout to <name>.out.
run() {
    local d="$tmp/$1" text=$2
    shift 2
    rm -rf "$d"
    mkdir -p "$d"
    [ -n "$text" ] && printf '%b' "$text" >"$d/autoexec.cfg"
    ctl --user-dir "$(engine_path "$d")" --language English --no-audio --fixed-dt 16 "$@" \
        >"$tmp/$(basename "$d").out" 2>"$tmp/$(basename "$d").err" </dev/null
}
# The topics `help` printed, in order: each probe below is `help <topic>`.
topics() { sed -n 's/^\[control\] \([a-z]*\) - .*/\1/p; s/^\[control\] Unknown help topic: \([a-z]*\) .*/\1/p' "$tmp/$1.out" | tr '\n' ' '; }
cfg() { tr -d '\r' <"$tmp/$1/lba2.cfg" | grep -v '^LastSave:'; }

# --- 1. order ---------------------------------------------------------------------------------
# Each line is `help <topic>`, so the topics printed are the order things ran in.
printf 'help wait\n// a comment; help give must not run\nexec inner\nwait 5\nhelp load ; help exec\n' >"$tmp/script.cfg"
d="$tmp/order"
mkdir -p "$d"
printf 'help cube // autoexec\n' >"$d/autoexec.cfg"
printf 'help key\nwait 2\nhelp tick\n' >"$d/inner.cfg" # exec reads from the user folder
ctl --user-dir "$(engine_path "$d")" --language English --no-audio --fixed-dt 16 \
    --exec-file "$(engine_path "$tmp/script.cfg")" --exec "help input" --exec-at 3 "help rec" \
    --tick 12 --exit >"$tmp/order.out" 2>"$tmp/order.err" </dev/null || fail "the order run failed: $(tail -2 "$tmp/order.err")"
got=$(topics order)
want="cube wait key input tick rec load exec "
[ "$got" = "$want" ] || fail "order: ran '$got', want '$want'"
grep -q '^\[control\] exec: .*autoexec.cfg$' "$tmp/order.out" || fail "order: autoexec.cfg did not say it ran"

run noauto 'help cube\n' --no-autoexec --exec "help input" --tick 2 --exit || fail "--no-autoexec run failed"
[ "$(topics noauto)" = "input " ] || fail "--no-autoexec: ran '$(topics noauto)'"

# --- 2. autoexec's settings last for the run --------------------------------------------------
SET='cam_ease_ms 450\nvsync off\n'
run base '' --tick 4 --exit || fail "baseline run failed"
run auto "$SET" --tick 4 --exit || fail "autoexec run failed"
run cmdline '' --exec "cam_ease_ms 450; vsync off" --tick 4 --exit || fail "--exec run failed"
run moved "$SET" --exec-at 2 "cam_ease_ms 500" --tick 4 --exit || fail "moved run failed"
[ -f "$tmp/base/lba2.cfg" ] || fail "the baseline wrote no lba2.cfg"
diff <(cfg base) <(cfg auto) >/dev/null || fail "autoexec.cfg's settings reached lba2.cfg: $(diff <(cfg base) <(cfg auto) | grep '^[<>]' | tr '\n' ' ')"
grep -q 'autoexec.cfg: FollowCamEaseMs 450 is for this run only; lba2.cfg keeps 300' "$tmp/auto.out" \
    || fail "autoexec.cfg did not say the ease setting is for the run only"
grep -q 'autoexec.cfg: VSync 0 is for this run only; lba2.cfg keeps 1' "$tmp/auto.out" \
    || fail "autoexec.cfg did not say vsync is for the run only"
grep -q '^\[control\] cam_ease_ms = 450' "$tmp/auto.out" || fail "autoexec.cfg's setting did not apply to the run"
cfg cmdline | grep -qx 'FollowCamEaseMs: 450' || fail "control: --exec's setting was not saved, so the comparison above proves nothing"
cfg cmdline | grep -qx 'VSync: 0' || fail "control: --exec's vsync was not saved"
cfg moved | grep -qx 'FollowCamEaseMs: 500' || fail "a value set after autoexec.cfg was not saved"
cfg moved | grep -qx 'VSync: 1' || fail "autoexec.cfg's vsync was saved once the player moved another setting"

# An exit from autoexec.cfg: the player's change before it is saved, autoexec's is not.
run exits 'cam_ease_ms 450\nwait 3\nexit\n' --exec-at 1 "vsync off" --tick 20 --exit || fail "the exit run failed"
cfg exits | grep -qx 'FollowCamEaseMs: 300' || fail "an exit from autoexec.cfg saved its ease setting"
cfg exits | grep -qx 'VSync: 0' || fail "an exit from autoexec.cfg dropped the player's vsync, set before it"

# --- 3. a script that did not finish, a file that is not there --------------------------------
if run unfinished '' --no-autoexec --exec "wait 50; help input" --tick 5 --exit; then
    fail "a script still waiting at the end passed the run"
fi
grep -q 'never finished: still waiting 45 tick' "$tmp/unfinished.err" || fail "the unfinished script was not named: $(tail -2 "$tmp/unfinished.err")"
# Nine command-line scripts alive at once: the ninth is refused, and the run must not pass. Eight
# is the control.
eight=()
for i in 1 2 3 4 5 6 7 8; do eight+=(--exec-at 1 "wait 2; help input"); done
run eightok '' --no-autoexec "${eight[@]}" --tick 6 --exit || fail "control: eight scripts at once failed the run"
if run nine '' --no-autoexec "${eight[@]}" --exec-at 1 "wait 2; help input" --tick 6 --exit; then
    fail "a refused --exec-at passed the run"
fi
grep -q 'was refused' "$tmp/nine.err" || fail "the refused script was not named: $(tail -2 "$tmp/nine.err")"
set +e
ctl --exec-file "$tmp/not-there.cfg" --tick 1 --exit >/dev/null 2>"$tmp/missing.err" </dev/null
rc=$?
set -e
[ "$rc" = 2 ] || fail "a missing --exec-file exited $rc, want 2"
grep -q 'cannot read' "$tmp/missing.err" || fail "a missing --exec-file did not say why"

# --- 4. a replay leaves autoexec.cfg alone ----------------------------------------------------
rec="$tmp/auto.rec"
run recorded "$SET" --load "$(engine_path "$LBA2_TEST_SAVE")" --record "$(engine_path "$rec")" --tick 40 --exit \
    || fail "the recording run failed"
grep -q 'exec: .*autoexec.cfg' "$tmp/recorded.out" || fail "autoexec.cfg did not run in the recorded session"
d="$tmp/recorded"
ctl --user-dir "$(engine_path "$d")" --language English --no-audio --fixed-dt 16 \
    --load "$(engine_path "$LBA2_TEST_SAVE")" --replay "$(engine_path "$rec")" --tick 60 --exit \
    >"$tmp/replay.out" 2>&1 </dev/null || fail "the replay failed: $(grep -m1 -E 'mismatch|failure' "$tmp/replay.out")"
! grep -q 'exec: .*autoexec.cfg' "$tmp/replay.out" || fail "the replay ran autoexec.cfg a second time"
grep -q 'replay ended' "$tmp/replay.out" || fail "the replay printed no summary"
grep -q 'first hash mismatch -1,' "$tmp/replay.out" || fail "the replay diverged: $(grep -m1 'replay ended' "$tmp/replay.out")"
# The recorder held autoexec's line as run-only, so the replay ran it from the recording.
LC_ALL=C grep -aq 'runonly cam_ease_ms 450' "$rec" || fail "the recording did not carry autoexec.cfg's line as runonly"
# Replayed into a folder with no autoexec.cfg, the recorded lines still last only for the run.
d="$tmp/replayfresh"
mkdir -p "$d"
ctl --user-dir "$(engine_path "$d")" --language English --no-audio --fixed-dt 16 \
    --load "$(engine_path "$LBA2_TEST_SAVE")" --replay "$(engine_path "$rec")" --tick 60 --exit \
    >"$tmp/replayfresh.out" 2>&1 </dev/null || fail "the replay into a fresh folder failed"
grep -q 'first hash mismatch -1,' "$tmp/replayfresh.out" || fail "the fresh replay diverged: $(grep -m1 'replay ended' "$tmp/replayfresh.out")"
cfg replayfresh | grep -qx 'FollowCamEaseMs: 300' || fail "a replay saved autoexec.cfg's ease setting"
cfg replayfresh | grep -qx 'VSync: 1' || fail "a replay saved autoexec.cfg's vsync"

# --- 5. the attract reel leaves autoexec.cfg for the game -------------------------------------
run demo 'help cube\n' --demo --exec "cube 193" --tick 5 --exit || fail "the --demo run failed"
! grep -q 'exec: .*autoexec.cfg' "$tmp/demo.out" || fail "the attract reel spent autoexec.cfg"

pass "autoexec, --exec-file, --exec and --exec-at ran in order with exec and wait; autoexec's settings stayed out of lba2.cfg while --exec's were saved; an exit from autoexec kept the player's change; an unfinished, a refused and a missing script failed; a replay left autoexec alone and saved none of its settings; the attract reel left it for the game"
