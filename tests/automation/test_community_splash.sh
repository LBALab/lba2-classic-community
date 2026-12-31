#!/usr/bin/env bash
# The port's own start-up screen (SOURCES/COMMUNITY_SPLASH.CPP), there only when community_splash
# asks for it. Told from the frames a start with its logos shows (`framedump`): every picture
# stands between black frames, and a frame's time says how long it stood.
#
#   1. Off, as it comes: the publisher's screen for 2 seconds, Adeline's for 3, the title.
#   2. On: the same, and the splash between Adeline's and the title, for 3 seconds. It is
#      assets/splash/community.pcx to the pixel, with one line of text centred under the name.
#   3. A key ends it as it ends the two before it.
#   4. On a wider screen it is as large as the logos, PictureSize's size, in the middle with its own
#      background round it.
#   5. A run that shows no logos (--boot title, --load) shows no splash either.
# Tier: medium
TESTNAME=community_splash
. "$(dirname "$0")/lib.sh"
precheck
python3 -c 'from PIL import Image' 2>/dev/null || skip "python3 with Pillow needed to read the frames"
software_renderer
export LC_ALL=C
LBA2_TEST_SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$LBA2_TEST_SAVE" ] || skip "fixture save missing: $LBA2_TEST_SAVE"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# run <name> <a line for lba2.cfg> <resolution> <key: pressed over and over, or -> <args...>
run() {
    local d="$tmp/$1" splash=$2 res=$3 key=$4
    shift 4
    mkdir -p "$d/user" "$d/frames"
    # A release that has a publisher's screen, whatever the data declares.
    printf 'Version: 3\nShowDistribLogo: 1\n%s\n' "$splash" >"$d/user/lba2.cfg"
    {
        printf 'framedump %s\n' "$(engine_path "$d/frames")"
        # A key the title does nothing with; the run is over once the title is there.
        [ "$key" = - ] || for _ in $(seq 300); do printf 'key %s 2\nwait 20000 polls\n' "$key"; done
    } >"$d/walk.cfg"
    ctl --user-dir "$(engine_path "$d/user")" --language English --resolution "$res" --vsync on \
        --fixed-dt 40 --exec-file "$(engine_path "$d/walk.cfg")" --tick 5 --exit "$@" \
        >"$d/log" 2>&1 </dev/null
    echo $? >"$d/rc"
}
ON='CommunitySplash: 1'
# The title's first frames are black.
TITLE='waitfor title; wait 30 polls; exit'
boot() { run "$@" --boot logos --exec "$TITLE"; }
boot off '' 640x480 - &
boot on "$ON" 640x480 - &
boot key "$ON" 640x480 f13 &
boot wide "$ON" 1280x720 f13 &
boot small "$ON"$'\n''PictureSize: 0' 1280x720 f13 &
wait
run title "$ON" 640x480 - --boot title --exec "$TITLE" &
run load "$ON" 640x480 - --load "$(engine_path "$LBA2_TEST_SAVE")" &
wait
for r in off on key wide small title load; do
    [ "$(cat "$tmp/$r/rc")" = 0 ] || fail "$r: the run failed: $(tail -2 "$tmp/$r/log")"
done

# seen <run> [height]: its pictures in order, each as <what>:<whole seconds its longest frame stood>.
# The splash has to be that high, 480 unless given.
# What is "splash", "title" for the last one, or a sum of the brightest frame.
seen() {
    python3 - "$REPO/assets/splash/community.pcx" "$tmp/$1/frames" "${2:-480}" <<'PY'
import hashlib, os, sys
from PIL import Image, ImageChops
splash = Image.open(sys.argv[1])
ground = tuple(splash.getpalette()[splash.getpixel((0, 0)) * 3:][:3])
ink = tuple(splash.getpalette()[255 * 3:][:3])
splash, folder, high = splash.convert("RGB"), sys.argv[2], int(sys.argv[3])
LINE = (0, 384, 640, 430)  # where the line of text goes
step = 480 / high  # a pixel of the screen in the picture's, which takes the one at or before it
wide = 640 * high // 480
splash = splash.transform((wide, high), Image.AFFINE, (step, 0, 0.001 - step / 2, 0, step, 0.001 - step / 2))

def is_splash(frame):
    x, y = (frame.width - wide) // 2, (frame.height - high) // 2
    want = Image.new("RGB", frame.size, ground)
    want.paste(splash, (x, y))
    box = ImageChops.difference(frame, want).getbbox()
    if box is None:
        return False
    text = frame.crop(box)
    line = [v / step + (y if i % 2 else x) for i, v in enumerate(LINE)]
    return (box[0] >= line[0] and box[1] >= line[1] and box[2] <= line[2] and box[3] <= line[3]
            and abs(box[0] + box[2] - frame.width) <= 4 and any(c == ink for _, c in text.getcolors(1 << 16)))

pictures, black = [], True
for name in sorted(os.listdir(folder)):
    path = os.path.join(folder, name)
    frame = Image.open(path).convert("RGB")
    dark = max(hi for _, hi in frame.getextrema()) < 8
    if not dark:
        if black:
            pictures.append([])
        pictures[-1].append((frame, os.path.getmtime(path)))
    black = dark
out = []
for p in pictures:
    stood = max([b[1] - a[1] for a, b in zip(p, p[1:])] or [0])
    top = max((f for f, _ in p), key=lambda f: sum(i * n for i, n in enumerate(f.convert("L").histogram())))
    what = "title" if p is pictures[-1] else hashlib.sha256(top.tobytes()).hexdigest()[:8]
    out.append("%s:%d" % ("splash" if any(is_splash(f) for f, _ in p) else what, stood + 0.05))
print(" ".join(out))
PY
}
off=$(seen off) on=$(seen on) key=$(seen key) wide=$(seen wide 720) small=$(seen small) title=$(seen title) load=$(seen load)
[ "$off" = title:0 ] && skip "this build shows no logos"

case "$off" in *:2\ *:3\ title:0) ;; *) fail "off, the start showed '$off', want a picture for 2 s, one for 3 s, the title" ;; esac
case "$off" in *splash*) fail "off, the splash is there: '$off'" ;; esac
want="${off% title:0} splash:3 title:0"
[ "$on" = "$want" ] || fail "on, the start showed '$on', want '$want'"
want=$(printf '%s' "$want" | sed 's/:[0-9]*/:0/g')
[ "$key" = "$want" ] || fail "with a key pressed at each, the start showed '$key', want '$want'"
case "$wide" in *:0\ *:0\ splash:0\ title:0) ;; *) fail "at 1280x720, with a key pressed at each, the start showed '$wide'" ;; esac
case "$small" in *:0\ *:0\ splash:0\ title:0) ;; *) fail "at 1280x720 with PictureSize 0, the start showed '$small'" ;; esac
[ "$title" = title:0 ] || fail "--boot title showed '$title', want the title alone"
case "$load" in *splash*) fail "a run on a save showed the splash: '$load'" ;; esac

pass "the splash is there when asked for, after the logos of 1997, and a key ends it"
