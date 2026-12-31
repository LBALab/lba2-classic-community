#!/usr/bin/env bash
# Skipping an automatic scene never fades the scene it leaves back in, whichever frame the key lands on (#425).
#
# Menus or Esc in a scene with a destination cube fades it to black and asks for that cube
# (ResetCinemaMode). The object loop ends that frame before it is drawn, and the throttle skips the
# loop on a frame with no simulation step, so a frame with a cube change pending gets one. Without
# it the scene being left is drawn, fades back in, and is replaced at full brightness.
#
# The ferry leaving Citadel Island for the Desert, at 4 ms a frame against the 16 ms step, so one
# frame in four has a step: the key goes in on four neighbouring frames, which covers both kinds.
# `framedump` writes every frame shown from the press on. A picture is told from another by its
# 32x24 thumbnail over its own average, which a fade leaves as it is. The first picture out of the
# black has to be the last one, the arrival, and not the one before it.
#
# Needs Pillow.
# Tier: medium
TESTNAME=skip_scene_fade
. "$(dirname "$0")/lib.sh"
precheck
python3 -c "from PIL import Image" 2>/dev/null || skip "Pillow not installed (pip install Pillow)"
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Off to be a Wizard.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"

WORK="$(mktemp -d "${TMPDIR:-/tmp}/lba2-skipfade-XXXXXX")"
trap 'rm -rf "$WORK"; _lib_cleanup' EXIT

# Ticket (game variable 13) in hand, the hero on the quay's ferry zone, and the ticket used.
BOARD="vargame 13 1; cube 43; wait 40; teleport 8192 800 20880; wait 20; useitem 13 8"

skip_at() { # skip_at <frames after boarding>
    local d="$WORK/$1"
    mkdir -p "$d/frames"
    cp "$SAVE" "$d/save.LBA"
    ctl_headless --load "$(engine_path "$d/save.LBA")" --fixed-dt 4 --fixed-timestep 16 \
        --exec "cubetrace 1; $BOARD; wait $1; cinema; framedump $(engine_path "$d/frames"); key menus 1; wait 6; framedump off" \
        --tick $(($1 + 90)) --exit >"$d/log" 2>&1
    echo $? >"$d/rc"
}

FRAMES="120 121 122 123"
for n in $FRAMES; do skip_at "$n" & done
wait

failures=""
for n in $FRAMES; do
    log="$WORK/$n/log"
    [ "$(cat "$WORK/$n/rc")" = 0 ] || fail "frame $n: the run failed: $(tail -2 "$log")"
    grep -q 'cinema = 65' "$log" || fail "frame $n: the ferry's automatic scene is not on, so there is nothing to skip"
    grep -q '\[cube\] island [0-9]*: -1 -> 65' "$log" || fail "frame $n: the key did not skip to the Desert (cube 65)"
    out=$(python3 - "$WORK/$n/frames" 2>&1 <<'PY'
import os, sys
from PIL import Image
folder = sys.argv[1]
def look(name):
    p = Image.open(os.path.join(folder, name)).convert("L").resize((32, 24), Image.BOX).tobytes()
    mean = sum(p) / len(p)
    return mean, [x / mean for x in p] if mean > 0 else None
def apart(a, b):
    return sum(abs(x - y) for x, y in zip(a[1], b[1])) / len(a[1])
f = [look(n) for n in sorted(os.listdir(folder))]
dark = next((i for i, (mean, _) in enumerate(f) if mean < 1), None)
if dark is None:
    sys.exit("no black frame in %d" % len(f))
lit = [x for x in f[dark:] if x[0] > 20]
if not lit:
    sys.exit("nothing comes out of the black in %d frames" % len(f))
if apart(f[0], lit[-1]) < 0.3:
    sys.exit("the scene left and the arrival look the same (%.2f)" % apart(f[0], lit[-1]))
old = sum(1 for x in lit if apart(x, f[0]) < apart(x, lit[-1]))
print("%d of %d lit frames after the black show the scene left" % (old, len(lit)))
sys.exit(1 if old else 0)
PY
    ) || failures="$failures"$'\n'"  frame $n: $out"
    echo "frame $n: $out"
done
[ -z "$failures" ] || fail "the scene left comes back after the fade to black:$failures"

pass "the skipped ferry goes from black to the Desert on four neighbouring frames"
