# shellcheck shell=bash
# Shared helpers for the scene-ownership fixtures: which pixels of a frame a draw owns, and
# whether a part that should be behind a body shows through it, under each renderer.
#
# One run, frozen on one frame (`freeze`), switches renderer and GpuScene (`runonly`) and
# takes four captures under each, all of the same frame:
#   full      the scene
#   again     the scene once more, which must be byte-identical to full: the control that
#             the frame is frozen, so every difference below is the part hidden
#   nopart    without the part (a `hide` line, such as `hide flow all`)
#   nobody    without the part and without the body (`hide obj N`)
# The pixels a part owns are the pixels that change when it is hidden: the part's are full
# against nopart, the body's are nopart against nobody. The body's outline has to come from
# frames without the part, since a pixel the part covers does not change when the body
# goes. The fault is part pixels inside the body's outline.
#
# The rules own_check applies, for a part software draws behind the body (in part or
# wholly):
#   software and GpuScene 1 put none of the part inside the body, and GpuScene 1 shows as
#   much of the part as software does, within half of it or 8 pixels, so one that drops the
#   part fails as one that draws it in front does;
#   GpuScene 0 under a GPU backend puts some there. The hybrid draws the part into the
#   software frame and presents that over the GPU's target, so it shows through: the
#   control that the measure can see the fault. Once the hybrid draws it behind, that
#   control needs another source.

# shellcheck disable=SC2034  # read by the fixtures that source this file
OWN_CONFIGS=(software:0 opengl:0 opengl:1 sdl3gpu:0 sdl3gpu:1)

# own_script <script out> <shot dir> <hide part> <hide body> <setup line>...: the console
# script for one run. Setup lines reach the frame; the script freezes there, lists the
# scene, and takes the four captures under each of OWN_CONFIGS.
own_script() {
    local out=$1 shots=$2 part=$3 body=$4 c r g tag
    shift 4
    {
        printf '%s\n' "$@"
        printf 'freeze 1\nwait 3\nscenelist\n'
        for c in "${OWN_CONFIGS[@]}"; do
            r=${c%%:*} g=${c#*:} tag="${c%%:*}-gs${c#*:}"
            printf 'runonly renderer %s\nrunonly gpuscene %s\nwait 8\n' "$r" "$g"
            printf 'screenshot %s\nwait 2\n' "$(engine_path "$shots/$tag-full.png")"
            printf 'screenshot %s\nwait 2\n' "$(engine_path "$shots/$tag-again.png")"
            printf '%s\nwait 2\nscreenshot %s\nwait 2\n' "$part" "$(engine_path "$shots/$tag-nopart.png")"
            printf '%s\nwait 2\nscreenshot %s\nwait 2\n' "$body" "$(engine_path "$shots/$tag-nobody.png")"
            printf 'hide none\nwait 2\n'
        done
    } >"$out"
}

# own_run <log> <user dir> <engine arg>...: one --headless-gpu run at 640x480, its own user
# folder with software and GpuScene 0 in its lba2.cfg; fails the fixture on a non-zero exit.
own_run() {
    local log=$1 ud=$2
    shift 2
    mkdir -p "$ud"
    printf 'Renderer: 0\nGpuScene: 0\n' >"$ud/lba2.cfg"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless-gpu --no-autosave ${NO_PACE[@]+"${NO_PACE[@]}"} \
        --user-dir "$(engine_path "$ud")" --language English --resolution 640x480 --fixed-dt 16 \
        "$@" --exit >"$log" 2>&1 || fail "non-zero exit ($?); log: $(tail -n 5 "$log")"
}

# own_tags <log>: the configs a renderer started for, as tags (software-gs0, opengl-gs1...).
# A backend with no device falls back to software; it is skipped with a note, or failed
# under LBA2_REQUIRE_GPU=1. Skips the fixture when no GPU backend started.
own_tags() {
    local log=$1 c r gpu=0
    OWN_TAGS=()
    for c in "${OWN_CONFIGS[@]}"; do
        r=${c%%:*}
        if [ "$r" != software ]; then
            if ! grep -q "renderer active: $r" "$log"; then
                [ "${LBA2_REQUIRE_GPU:-}" = 1 ] && fail "$r did not start under --headless-gpu"
                echo "note: $r did not start here, not checked" >&2
                continue
            fi
            gpu=1
        fi
        OWN_TAGS+=("${c%%:*}-gs${c#*:}")
    done
    [ "$gpu" = 1 ] || skip "neither GPU renderer starts here"
}

# own_check <shot dir> <part name> <body name> <tag>...: names as a sentence takes them ("the
# wake", "Twinsen"); measures each tag, prints a line per
# tag, and applies the rules above; prints the faults and returns 1 when any rule fails.
own_check() {
    python3 - "$@" <<'PY'
import os
import sys
from PIL import Image, ImageChops

shots, part_name, body_name, tags = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:]


def load(tag, kind):
    path = os.path.join(shots, "%s-%s.png" % (tag, kind))
    if not os.path.exists(path):
        print("%s: no %s capture" % (tag, kind))
        sys.exit(1)
    return Image.open(path).convert("RGB")


def owned(a, b):
    """The pixels that differ between two captures, as a 0/255 mask."""
    return ImageChops.difference(a, b).convert("L").point(lambda v: 255 if v else 0)


def count(m):
    return m.size[0] * m.size[1] - m.histogram()[0]


bad = 0
part = {}
for tag in tags:
    full, again = load(tag, "full"), load(tag, "again")
    nopart, nobody = load(tag, "nopart"), load(tag, "nobody")
    drift = count(owned(full, again))
    p = owned(full, nopart)
    b = owned(nopart, nobody)
    inside = count(ImageChops.multiply(p, b))
    part[tag] = count(p)
    print("  %-12s %s %5d px, %s %6d px, %s inside %s %5d px"
          % (tag, part_name, part[tag], body_name, count(b), part_name, body_name, inside))
    if drift:
        print("%s: the frame changed between two captures (%d px), so it is not frozen" % (tag, drift))
        bad += 1
        continue
    if not count(b):
        print("%s: %s owns no pixels; the frame is not the one staged" % (tag, body_name))
        bad += 1
    elif tag.endswith("-gs0") and not tag.startswith("software"):
        if not inside:
            print("%s: the hybrid puts none of %s inside %s, so the measure has no"
                  " control left (see ownlib.sh)" % (tag, part_name, body_name))
            bad += 1
    elif inside:
        print("%s: %d px of %s show through %s" % (tag, inside, part_name, body_name))
        bad += 1
sw = part.get("software-gs0", 0)
for tag in tags:
    if tag.endswith("-gs1") and abs(part[tag] - sw) > max(sw // 2, 8):
        print("%s: %d px of %s, against %d in software" % (tag, part[tag], part_name, sw))
        bad += 1
sys.exit(1 if bad else 0)
PY
}
