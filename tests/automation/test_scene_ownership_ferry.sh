#!/usr/bin/env bash
# The ferry's wake stays behind the ferry under every renderer that draws the scene itself.
#
# The attract reel (cube 193) crosses on the ferry: a body (FERRY, body FERRY_BODY) with
# flows of particles behind it for its wake. Software draws the wake first and the hull over
# it; the hybrid (GpuScene 0) shows the wake through the hull; GpuScene 1 draws the wake into
# the GPU's target with the depth test. The game's own case of what
# test_scene_ownership.sh stages in a second: the measure and its rules are in ownlib.sh
# (the hybrid put 106 pixels of a 233-pixel wake inside the ferry at 640x480 when this was
# written).
#
# Object numbers depend on the run's mode, so the check first confirms FERRY is the ferry in
# this run's `scenelist`. A machine where a renderer gets no device skips that renderer;
# LBA2_REQUIRE_GPU=1 makes that a failure instead. Needs Pillow.
# Tier: big
TESTNAME=scene_ownership_ferry
: "${LBA2_TEST_TIMEOUT:=300}"
export LBA2_TEST_TIMEOUT
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/ownlib.sh"
# No display needed: see test_headless_gpu.sh.
have_display() { return 0; }
precheck
python3 -c "from PIL import Image" 2>/dev/null || skip "Pillow not installed (pip install Pillow)"
# The renderer comes from the run's own lba2.cfg and the script; this would override it.
unset LBA2_GPU_RENDERER

# Where the reel is mid-crossing at --fixed-dt 16, and the ferry's number in that frame.
CROSSING_TICK=7880 FERRY=10 FERRY_BODY=165

WORK="$(mktemp -d "${TMPDIR:-/tmp}/lba2-ferry-XXXXXX")"
trap 'rm -rf "$WORK"; _lib_cleanup' EXIT
mkdir -p "$WORK/shots" "$WORK/user"

own_script "$WORK/user/ferry.cfg" "$WORK/shots" "hide flow all" "hide obj $FERRY" \
    "cube 193" "wait $CROSSING_TICK"
own_run "$WORK/run.log" "$WORK/user" --demo --exec-file "$(engine_path "$WORK/user/ferry.cfg")" \
    --tick $((CROSSING_TICK + 300))

grep -qE "obj $FERRY body=$FERRY_BODY " "$WORK/run.log" \
    || fail "obj $FERRY is not the ferry (body $FERRY_BODY) in this run; the scene lists: $(grep -E '\] +obj [0-9]+ body=' "$WORK/run.log" | tr -s ' ' | tr '\n' ';')"

own_tags "$WORK/run.log"
out=$(own_check "$WORK/shots" "the wake" "the ferry" "${OWN_TAGS[@]}") || fail "the wake and the ferry:"$'\n'"$out"
printf '%s\n' "$out"

pass "the wake stays behind the ferry in software and under GpuScene 1, and shows through it in the hybrid (the control): ${OWN_TAGS[*]}"
