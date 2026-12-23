#!/usr/bin/env bash
# ui pcx-message: a dialogue picture fitted to the frame, or left at its own size (#429).
#
# The scripts' pictures with text over them (LM_PCX_MESS_OBJ: EffectPcxMess) are
# 640x480 bitmaps. They used to stay a centred 640x480 box at every resolution,
# with the text kept inside it. Now PictureSize
# (cvar gfx_picture_size) chooses: fit to screen (the default) scales the
# picture by the largest uniform factor that fits the frame, nearest-neighbour,
# and centres it (Video_ComputePictureRect, VIDEO_FIT.H); original size keeps
# the centred 640x480 box. The text follows the picture either way.
# The movies' own size (FullScreen) has no say: every capture runs with it set the other way.
#
# Fixture: Citadel's "Cross-section of Twinsun" (pcx 18, text 226: the script's
# pcx_mess_obj(18, 0, 0, 226)), over Anon1's Citadel text bank. The captures:
#   1. 640x480: matches the golden. Both settings are the same layout there.
#   2. 1280x720, original size: the centred 640x480 crop matches the golden, and
#      everything around it is black.
#   3. 1280x720, fit: the picture fills the height (960x720 at x 160) with black
#      pillars, and its lower right, where no text is drawn, is the golden's
#      pixels scaled nearest-neighbour, pixel for pixel.
#   4. 1280x1024, fit: the picture fills the width (1280x960 at y 32) with black
#      bands above and below, checked the same way.
#   5. 320x200, smaller than the picture: both settings scale it down to fit, the same
#      frame. The narrow text box leaves a line of one word, which divided by zero.
#
# Regenerate the golden with: LBA2_UI_REGEN=1 bash tests/automation/test_ui_pcx_fit.sh
# Tier: medium
TESTNAME=ui_pcx_fit
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
GOLDEN="$REPO/tests/savegame/corpus/baselines/ui/pcx_message_Anon1_t226.png"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
python3 -c "from PIL import Image" 2>/dev/null || skip "Pillow not installed (pip install Pillow)"

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

capture() { # capture <resolution> <PictureSize 0|1> <out.png>
    local res="$1" fit="$2" out="$3" dir
    dir="$WORK/$(basename "$out" .png)"
    mkdir -p "$dir/user"
    cp "$SAVE" "$dir/s.LBA"
    # The HD views off: the speech bubble over the picture is placed where the speaker stands in
    # the scene, which they move; without them it is where the golden has it.
    printf 'PictureSize: %s\nFullScreen: %s\nInteriorView: 0\nExteriorFov: 0\n' "$fit" "$((1 - fit))" >"$dir/user/lba2.cfg"
    # At tick 30, once the save's scene and its text bank are up; the capture is
    # taken from Dial's typewriter loop, which then ends without waiting for a key.
    LBA2_USER_DIR="$dir/user" ctl_headless_at "$res" --load "$dir/s.LBA" \
        --exec-at 30 "ui pcx-message 36 226 $(engine_path "$out")" \
        --fixed-dt 16 --tick 200 --exit >"$dir/out.txt" 2>&1 ||
        fail "ui pcx-message at $res (PictureSize $fit) returned non-zero"
    [ -s "$out" ] || fail "no capture written at $res (PictureSize $fit): $(tail -3 "$dir/out.txt")"
}

capture 640x480 1 "$WORK/p640.png"
if [ "${LBA2_UI_REGEN:-}" = 1 ]; then
    mkdir -p "$(dirname "$GOLDEN")"
    cp "$WORK/p640.png" "$GOLDEN"
    pass "regenerated golden: $(basename "$GOLDEN")"
fi
[ -f "$GOLDEN" ] || fail "golden not committed yet: $GOLDEN"

capture 1280x720 0 "$WORK/orig720.png"
capture 1280x720 1 "$WORK/fit720.png"
capture 1280x1024 1 "$WORK/fit1024.png"
capture 320x200 0 "$WORK/orig200.png"
capture 320x200 1 "$WORK/fit200.png"

problems="$(python3 - "$GOLDEN" "$WORK" <<'EOF'
import sys
from PIL import Image

golden = Image.open(sys.argv[1]).convert('RGB')
work = sys.argv[2]
out = []


def load(name):
    return Image.open(work + '/' + name).convert('RGB')


def black_outside(img, box, what):
    x0, y0, x1, y1 = box
    w, h = img.size
    px = img.load()
    for y in range(h):
        inside_row = y0 <= y < y1
        for x in range(w):
            if inside_row and x0 <= x < x1:
                continue
            if px[x, y] != (0, 0, 0):
                out.append(f'{what}: pixel {x},{y} outside the picture {box} is {px[x, y]}, not black')
                return


def scaled_matches(img, box, region, what):
    # region: part of the fitted picture, in picture coordinates, where no text is drawn
    x0, y0, x1, y1 = box
    pw, ph = x1 - x0, y1 - y0
    gx = golden.load()
    px = img.load()
    for y in range(region[1], region[3]):
        sy = y * 480 // ph
        for x in range(region[0], region[2]):
            sx = x * 640 // pw
            if px[x0 + x, y0 + y] != gx[sx, sy]:
                out.append(f'{what}: picture pixel {x},{y} is {px[x0 + x, y0 + y]}, '
                           f'the golden scaled has {gx[sx, sy]} (source {sx},{sy})')
                return


p640 = load('p640.png')
if p640.size != (640, 480) or p640.tobytes() != golden.tobytes():
    out.append('640x480: the capture differs from the golden')

orig = load('orig720.png')
crop = orig.crop((320, 120, 960, 600))
if crop.tobytes() != golden.tobytes():
    out.append('1280x720 original size: the centred 640x480 crop differs from the golden')
black_outside(orig, (320, 120, 960, 600), '1280x720 original size')

fit = load('fit720.png')
black_outside(fit, (160, 0, 1120, 720), '1280x720 fit')
scaled_matches(fit, (160, 0, 1120, 720), (480, 400, 960, 720), '1280x720 fit')

tall = load('fit1024.png')
black_outside(tall, (0, 32, 1280, 992), '1280x1024 fit')
scaled_matches(tall, (0, 32, 1280, 992), (640, 540, 1280, 960), '1280x1024 fit')

small = load('fit200.png')
black_outside(small, (27, 0, 293, 200), '320x200 fit')
if load('orig200.png').tobytes() != small.tobytes():
    out.append('320x200: original size, which does not fit the frame, differs from fit')

print('\n'.join(out))
EOF
)"
[ -z "$problems" ] || fail "a dialogue picture:
$problems"
pass "640x480 matches its golden; at 1280x720 original size is the centred 640x480, fit fills the height with the picture scaled; at 1280x1024 fit fills the width; at 320x200 both scale it down"
