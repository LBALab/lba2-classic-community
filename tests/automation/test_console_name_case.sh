#!/usr/bin/env bash
# Command and cvar names typed in any case, in the engine with everything it registers.
#
#   1. No two names differ by case alone, or one of them could not be reached.
#   2. A command, a cvar and `get` in capitals do what they do in lower case.
#   3. The recorder leaves out `Exec` and `Rec` as it does `exec` and `rec`: held in the file,
#      the replay would run the script's lines twice and steer the recorder.
# Tier: small
TESTNAME=console_name_case
. "$(dirname "$0")/lib.sh"
precheck
need_save

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT
save="$(engine_path "$LBA2_TEST_SAVE")"
rec="$(engine_path "$tmp/case.rec")"
user="$tmp/user"
mkdir -p "$user"
printf 'fps\n' >"$user/once.cfg" # a bare name toggles: run twice, it is back where it was

# run <name> <args...>: stdout to <name>.out
run() {
    local name=$1
    shift
    ctl --user-dir "$(engine_path "$user")" --language English --fixed-dt 16 "$@" >"$tmp/$name.out" 2>&1 </dev/null
}

# --- 1. names --------------------------------------------------------------------------------
run names --exec "cmdlist; varlist" --tick 2 --exit || fail "the listing run failed"
names=$({ printf 'help\ncmdlist\nvarlist\nget\n'; tr -d '\r' <"$tmp/names.out" | sed -n 's/^\[control\]   \([^ ]*\).*/\1/p'; } | tr '[:upper:]' '[:lower:]' | sort)
[ "$(wc -l <<<"$names")" -gt 100 ] || fail "cmdlist and varlist printed only $(wc -l <<<"$names") names"
[ -z "$(uniq -d <<<"$names")" ] || fail "the same name twice, case aside: $(uniq -d <<<"$names" | tr '\n' ' ')"

# --- 2. commands and cvars -------------------------------------------------------------------
json="$(engine_path "$tmp/state.json")"
run typed --load "$save" --exec "CUBE 100; Cam_Ease_Ms 450; Get CAM_EASE_MS" --tick 3 --dump-state "$json" --exit ||
    fail "the run in capitals failed"
[ "$(jget "$json" "d['scene']['cube']")" = 100 ] || fail "CUBE 100 went to cube $(jget "$json" "d['scene']['cube']")"
[ "$(grep -c '^\[control\] cam_ease_ms = 450' "$tmp/typed.out")" = 2 ] ||
    fail "Cam_Ease_Ms 450 and Get CAM_EASE_MS printed: $(grep -ai cam_ease_ms "$tmp/typed.out" | tr '\n' ' ')"

# --- 3. a recording --------------------------------------------------------------------------
run recorded --load "$save" --exec-at 5 "Rec start $rec" --exec-at 10 "Exec once" --exec-at 20 "Rec stop" --tick 25 --exit ||
    fail "the recording run failed"
[ -s "$rec" ] || fail "Rec start wrote no recording"
[ "$(grep -c '^\[control\] fps = 1' "$tmp/recorded.out")" = 1 ] || fail "Exec did not run its file once"
LC_ALL=C grep -aq 'fps' "$rec" || fail "the recording does not hold the script's line"
! LC_ALL=C grep -aqE 'Exec once|Rec stop' "$rec" || fail "the recording holds Exec or Rec"
run replayed --load "$save" --replay "$rec" --exec-at 30 "get fps" --tick 40 --exit || fail "the replay failed"
grep -q 'replay ended' "$tmp/replayed.out" || fail "the replay printed no summary"
grep -q '^\[control\] fps = 1' "$tmp/replayed.out" || fail "the replay did not run the script's line once"

pass "$(wc -l <<<"$names") names, none alike but for case; capitals reach commands and cvars; Exec and Rec stay out of a recording"
