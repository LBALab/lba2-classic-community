#!/usr/bin/env bash
# A script's picture with its text in a box under it (PictureText, #946).
#
# The scripts' pictures with text over them (LM_PCX_MESS_OBJ: EffectPcxMess) are covered by
# it, the part it is about included. With PictureText 1 (cvar gfx_picture_text) the picture is
# fitted above a box of four lines at the bottom of the frame and the text goes in the box.
# With it off, the default, test_ui_pcx_fit.sh holds the layout to its golden.
#
# The pictures here are Citadel's "Cross-section of Twinsun" (pcx 18, text 226: the script's
# pcx_mess_obj(18, 0, 0, 226)) over Anon1's Citadel text bank, and the same picture with
# another text of that bank (595, long enough for two pages of the box). The checks:
#   1. At 1280x720 and 1920x1080, and at 1280x720 with the picture at its own size: the
#      picture is where it belongs with black round it, a part the golden has no text on is
#      the golden scaled, the rows above the box are the same whatever the text, so none of
#      it is over the picture, and the box holds the legend's four lines.
#   2. At 640x480 the picture fills the frame at its own size, so the setting changes nothing.
#   3. The box has other pages than the text over the picture, so the setting is recorded: a
#      recording made with it on replays on a config with it off, and one from before it
#      existed replays with the text over the picture on a config with it on. On the
#      config's own value (--replay-own-settings) the first does not reproduce.
# Tier: medium
TESTNAME=ui_pcx_text
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
GOLDEN="$REPO/tests/savegame/corpus/baselines/ui/pcx_message_Anon1_t226.png"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
[ -f "$GOLDEN" ] || skip "golden missing: $GOLDEN"
python3 -c "from PIL import Image" 2>/dev/null || skip "Pillow not installed (pip install Pillow)"

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"; _lib_cleanup' EXIT

# user <dir> <PictureText> <PictureSize>: a user folder of the run's own, and the save in it.
# The HD views off, as in test_ui_pcx_fit.sh: they move the speech bubble, which the command
# draws and the scripts do not.
user() {
    mkdir -p "$1/user"
    cp "$SAVE" "$1/s.LBA"
    printf 'PictureText: %s\nPictureSize: %s\nInteriorView: 0\nExteriorFov: 0\n' "$2" "$3" >"$1/user/lba2.cfg"
}

capture() { # capture <resolution> <PictureText> <PictureSize> <text> <name>
    local res="$1" text="$4" name="$5" dir="$WORK/$5"
    user "$dir" "$2" "$3"
    # A big step, so that the page is all written when the capture is taken from Dial's
    # typewriter loop.
    LBA2_USER_DIR="$dir/user" ctl_headless_at "$res" --headless --no-autosave --load "$(engine_path "$dir/s.LBA")" \
        --exec-at 30 "ui pcx-message 36 $text $(engine_path "$WORK/$name.png")" \
        --fixed-dt 250 --tick 40 --exit >"$dir/out.txt" 2>&1 ||
        fail "ui pcx-message at $res ($name) returned non-zero"
    [ -s "$WORK/$name.png" ] || fail "no capture written at $res ($name): $(tail -3 "$dir/out.txt")"
}

for res in 1280x720 1920x1080; do
    capture "$res" 1 1 226 "fit-$res"
    capture "$res" 1 1 595 "fit-$res-other"
done
capture 1280x720 1 0 226 orig-1280x720
capture 1280x720 1 0 595 orig-1280x720-other
capture 640x480 1 1 226 on-640x480
capture 640x480 0 1 226 off-640x480

problems="$(python3 - "$GOLDEN" "$WORK" <<'EOF'
import sys
from PIL import Image

golden = Image.open(sys.argv[1]).convert('RGB').load()
work = sys.argv[2]
out = []


def load(name):
    return Image.open(work + '/' + name + '.png').convert('RGB')


# The four lines of the box are 38 apart, the first 8 below its top, which is 175 above the
# last row.
def box_top(h):
    return h - 1 - 175


# picture: where the picture goes, x0, y0, width, height. The part of it compared with the golden
# is its lower left, the Temple of Bu included, clear of the golden's text and of the bubble.
def check(name, picture):
    img = load(name)
    px = img.load()
    w, h = img.size
    x0, y0, pw, ph = picture
    top = box_top(h)
    for y in range(top):
        for x in range(w):
            if not (x0 <= x < x0 + pw and y0 <= y < y0 + ph) and px[x, y] != (0, 0, 0):
                out.append(f'{name}: pixel {x},{y} above the box and outside the picture {picture} is {px[x, y]}')
                return
    for y in range(ph):
        sy = y * 480 // ph
        for x in range(pw):
            sx = x * 640 // pw
            if sx < 325 and sy >= 310 and px[x0 + x, y0 + y] != golden[sx, sy]:
                out.append(f'{name}: picture pixel {x},{y} is {px[x0 + x, y0 + y]}, '
                           f'the golden has {golden[sx, sy]} at {sx},{sy}')
                return
    other = load(name + '-other')
    if img.crop((0, 0, w, top)).tobytes() != other.crop((0, 0, w, top)).tobytes():
        out.append(f'{name}: the rows above the box change with the text')
    for line in range(4):
        y = top + 8 + 38 * line
        lit = sum(1 for yy in range(y + 8, y + 30) for x in range(16, 400) if max(px[x, yy]) > 90)
        if lit < 200:
            out.append(f'{name}: line {line + 1} of the legend is not in the box ({lit} lit pixels)')


check('fit-1280x720', (277, 0, 725, 544))
check('fit-1920x1080', (357, 0, 1205, 904))
check('orig-1280x720', (320, 32, 640, 480))
if load('on-640x480').tobytes() != load('off-640x480').tobytes():
    out.append('at 640x480 the setting changes the picture')
print('\n'.join(out))
EOF
)"
[ -z "$problems" ] || fail "the text under a picture:
$problems"

# Text 4 is one page over the picture and four in the box at 1280x1024. Each run gives it one
# key press for each of its pages, a while after the page is written, then a walk, which starts
# at another tick if a page more or fewer took a key.
record() { # record <PictureText> <pages> <name>
    local dir="$WORK/$3" keys="" n
    user "$dir" "$1" 1
    for ((n = 0; n < $2; n++)); do keys="${keys}waitfor dialog; wait 200 polls; key enter 3; "; done
    LBA2_USER_DIR="$dir/user" ctl_headless_at 1280x1024 --load "$(engine_path "$dir/s.LBA")" --record "$(engine_path "$dir/s.rec")" \
        --exec-at 30 "ui pcx-message 36 4 -; input up 40" --exec "${keys}waitfor play" \
        --fixed-dt 16 --tick 160 --exit >"$dir/out.txt" 2>&1 ||
        fail "recording with PictureText $1 returned non-zero: $(tail -3 "$dir/out.txt")"
    [ -s "$dir/s.rec" ] || fail "no recording written with PictureText $1"
}

# replay <recording> <PictureText> <name> [extra args]: the summary line goes to VERDICT, the
# output to <name>/out.txt.
replay() {
    local rec="$1" dir="$WORK/$3"
    user "$dir" "$2" 1
    LBA2_USER_DIR="$dir/user" ctl_headless_at 1280x1024 --load "$(engine_path "$dir/s.LBA")" --replay "$(engine_path "$rec")" \
        --fixed-dt 16 --tick 300 "${@:4}" --exit >"$dir/out.txt" 2>&1
    VERDICT="$(grep -m1 'replay ended' "$dir/out.txt")"
}
reproduced() { printf '%s\n' "$VERDICT" | grep -q 'first hash mismatch -1'; }

record 1 4 rec-on
replay "$WORK/rec-on/s.rec" 0 replay-on
reproduced || fail "a recording made with the text under the picture, on a config with it over the picture: ${VERDICT:-no summary}"
replay "$WORK/rec-on/s.rec" 0 replay-own --replay-own-settings
! reproduced || fail "the recorded keys do the same whatever the setting, so the replays prove nothing"

# A recording from before the setting existed: one made with it off, without the header's line.
record 0 1 rec-off
python3 - "$WORK/rec-off/s.rec" "$WORK/older.rec" <<'EOF' || fail "the recording carries no PictureText"
import sys

head, rest = open(sys.argv[1], 'rb').read().split(b'\n\n', 1)
lines = head.split(b'\n')
kept = [line for line in lines if not line.startswith(b'settings.PictureText=')]
open(sys.argv[2], 'wb').write(b'\n'.join(kept) + b'\n\n' + rest)
sys.exit(len(kept) != len(lines) - 1)
EOF
replay "$WORK/older.rec" 1 replay-older
grep -q 'predates PictureText: replaying at its value from before, 0' "$WORK/replay-older/out.txt" ||
    fail "a recording without the setting is not replayed at its value from before"
reproduced || fail "a recording from before the setting, on a config with it on: ${VERDICT:-no summary}"

pass "the picture is whole above the box at 1280x720 and 1920x1080, and as it was at 640x480; recordings replay with the layout they were made with"
