#!/usr/bin/env bash
# A particle flow staged behind Twinsen stays behind him under every renderer that draws the
# scene itself: the class of the ferry's wake showing through its hull, without the reel.
#
# Outdoors (cube 42, the fixture save), `spawn` puts two copies of flow FLOW on Twinsen, AGE
# ms into their flight: one DIST further from the camera, where software draws him over all
# of it, and one DIST to his right, clear of him, the witness that a renderer draws flows at
# all (a GpuScene 1 that dropped them would otherwise pass, hiding everything). Both are
# placed from the camera, so the case holds on game data that puts Twinsen elsewhere in
# this save. The measure and its rules are in ownlib.sh: software and GpuScene 1 put none
# of the flows inside Twinsen and show the same amount of them, and the hybrid (GpuScene 0)
# shows the one behind through him, the control that the measure can see the fault (198 of
# 403 flow pixels inside him at 640x480 when this was written, against 205 visible in
# software). test_scene_ownership_ferry.sh is the game's own case.
#
# A machine where a renderer gets no device skips that renderer; LBA2_REQUIRE_GPU=1 makes
# that a failure instead. Needs Pillow.
# Tier: medium
TESTNAME=scene_ownership
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/ownlib.sh"
# No display needed: see test_headless_gpu.sh.
have_display() { return 0; }
precheck
python3 -c "from PIL import Image" 2>/dev/null || skip "Pillow not installed (pip install Pillow)"
LBA2_TEST_SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$LBA2_TEST_SAVE" ] || skip "fixture save missing: $LBA2_TEST_SAVE"
# The renderer comes from the run's own lba2.cfg and the script; this would override it.
unset LBA2_GPU_RENDERER

# Flow 1 is a 70-dot spray.
FLOW=1 DIST=600 AGE=400

WORK="$(mktemp -d "${TMPDIR:-/tmp}/lba2-owner-XXXXXX")"
trap 'rm -rf "$WORK"; _lib_cleanup' EXIT
mkdir -p "$WORK/shots" "$WORK/user"

own_script "$WORK/user/stage.cfg" "$WORK/shots" "hide flow all" "hide obj 0" \
    "wait 20" "spawn flow $FLOW on 0 behind $DIST age $AGE" "spawn flow $FLOW on 0 aside $DIST age $AGE"
own_run "$WORK/run.log" "$WORK/user" --load "$(engine_path "$LBA2_TEST_SAVE")" \
    --exec-file "$(engine_path "$WORK/user/stage.cfg")" --tick 300

[ "$(grep -cE "spawn: flow [0-9]+ at" "$WORK/run.log")" = 2 ] \
    || fail "the flows were not staged: $(grep 'spawn' "$WORK/run.log" | tr '\n' ';')"

own_tags "$WORK/run.log"
out=$(own_check "$WORK/shots" "the flows" Twinsen "${OWN_TAGS[@]}") || fail "the flows and Twinsen:"$'\n'"$out"
printf '%s\n' "$out"

pass "a flow staged behind Twinsen stays behind him in software and under GpuScene 1, and shows through him in the hybrid (the control): ${OWN_TAGS[*]}"
