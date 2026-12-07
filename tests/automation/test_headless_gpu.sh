#!/usr/bin/env bash
# --headless-gpu runs the OpenGL and SDL3 GPU renderers with no visible window, and its screenshot is what the window showed.
# Each renderer must start rather than fall back to software, play the same game as a software
# --headless run of the same inputs, and give the same picture when run twice. A machine with no
# GPU device for the real video driver (a Linux box under SDL's dummy driver) skips a renderer
# that does not start; LBA2_REQUIRE_GPU=1 makes that a failure instead.
# Tier: big
TESTNAME=headless_gpu
. "$(dirname "$0")/lib.sh"
precheck
need_save
# The renderer each run uses comes from its own lba2.cfg; this would override it.
unset LBA2_GPU_RENDERER

WORK="$(mktemp -d "${TMPDIR:-/tmp}/lba2-hgpu-XXXXXX")"
trap 'rm -rf "$WORK"; _lib_cleanup' EXIT

# run <tag> <--headless|--headless-gpu> <Renderer cfg value>: a scripted walk, then the
# state and the screenshot. Each run has its own user folder, so the renderer comes from
# its own lba2.cfg and the player's is never touched.
run() {
    local tag=$1 mode=$2 renderer=$3 ud="$WORK/user-$1"
    mkdir -p "$ud"
    printf 'Renderer: %s\n' "$renderer" >"$ud/lba2.cfg"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" "$mode" --no-autosave ${NO_PACE[@]+"${NO_PACE[@]}"} \
        --user-dir "$(engine_path "$ud")" --language English --resolution 640x480 --fixed-dt 16 \
        --load "$(engine_path "$LBA2_TEST_SAVE")" --exec-at 30 "input fwd 60" --tick 300 \
        --screenshot "$(engine_path "$WORK/$tag.png")" --dump-state "$(engine_path "$WORK/$tag.json")" \
        --exit >"$WORK/$tag.log" 2>&1 || fail "$tag: non-zero exit ($?)"
}

# The game state with what is not game state taken out: wall time, the clock's rate, and
# the log, which names the renderer.
same_state() { # same_state <tag> <tag>
    python3 - "$WORK/$1.json" "$WORK/$2.json" <<'PY'
import json, sys
def load(p):
    d = json.load(open(p))
    for k in ("wall_ms", "clock_src_ms", "fps", "log"):
        d.pop(k, None)
    return d
a, b = load(sys.argv[1]), load(sys.argv[2])
diff = sorted(k for k in set(a) | set(b) if a.get(k) != b.get(k))
if diff:
    print("differs in: " + ", ".join(diff))
    sys.exit(1)
PY
}

run sw --headless 0
# A platform with no GPU renderer to hide (SDL2, null, UWP) refuses the flag, and a
# machine whose video driver cannot start has nothing to run it on: both skip.
timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless-gpu --no-autosave --user-dir "$(engine_path "$WORK/probe")" \
    --language English --tick 1 --exit >"$WORK/probe.log" 2>&1 \
    || skip "--headless-gpu does not run here: $(grep -m1 -iE 'headless-gpu|video|error' "$WORK/probe.log")"
run sw-hidden --headless-gpu 0
same_state sw sw-hidden || fail "software under --headless-gpu played differently from --headless"
cmp -s "$WORK/sw.png" "$WORK/sw-hidden.png" \
    || fail "software under --headless-gpu drew a different picture from --headless"

checked=""
for pair in opengl:1 sdl3gpu:2; do
    name=${pair%%:*}
    run "$name-a" --headless-gpu "${pair#*:}"
    if ! grep -q "renderer active: $name" "$WORK/$name-a.log"; then
        [ "${LBA2_REQUIRE_GPU:-}" = 1 ] && fail "$name did not start under --headless-gpu"
        echo "note: $name did not start here, not checked"
        continue
    fi
    ! grep -q "window capture" "$WORK/$name-a.log" \
        || fail "$name: the screenshot is not the window's: $(grep -m1 'window capture' "$WORK/$name-a.log")"
    same_state sw "$name-a" || fail "$name played differently from software"
    run "$name-b" --headless-gpu "${pair#*:}"
    cmp -s "$WORK/$name-a.png" "$WORK/$name-b.png" || fail "$name drew a different picture on a second run"
    checked="$checked $name"
done
[ -n "$checked" ] || skip "neither GPU renderer starts here"

pass "software is the same hidden or headless;$checked start, play as software does and repeat their picture"
