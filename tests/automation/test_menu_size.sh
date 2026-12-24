#!/usr/bin/env bash
# The new menu grows with the screen (SOURCES/OPTIONS/OPTIONS_CANVAS.CPP): a 960x540 composition on
# a screen 3:2 or wider, the 640x480 column on any other, as large as it fits.
#
#   1. The canvas the menu lays itself out on, at each size, and no page traces a problem.
#   2. At 1920x1080 a page is the 960x540 one, every pixel four, but for the cursor's row: its
#      plasma is drawn at the screen's own size.
#   3. Between whole sizes, at 1280x720, its letters are there, in proportion.
#   4. A resolution changed on the page lays it out again.
# Tier: medium
TESTNAME=menu_size
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "python3 needed to read the frames"
software_renderer
export LC_ALL=C
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# run <name> <size> <commands on Display and graphics>: a fresh install, on black.
run() {
    local d="$tmp/$1"
    mkdir -p "$d/frames"
    printf '%b' "menutrace 1\nmenu_system 1\nmenu_background 3\nwaitfor title\nkey down 2\nwaitfor cursor Options Menu\nkey enter 2\nwaitfor menu Options\nkey down 2\nwaitfor cursor Display and graphics\nkey enter 2\nwaitfor menu Display and graphics\n$3wait 200 polls\nframedump $(engine_path "$d/frames")\nwait 3 polls\nframedump off\nkey esc 2\nwaitfor menu Options\nexit\n" >"$tmp/$1.cfg"
    ctl --user-dir "$(engine_path "$d")" --language English --resolution "$2" --vsync on --no-autosave \
        --fixed-dt 16 --boot title --exec-file "$(engine_path "$tmp/$1.cfg")" --tick 600 --exit \
        >"$tmp/$1.out" 2>"$tmp/$1.err" </dev/null
    echo $? >"$tmp/$1.rc"
}
for size in 640x480 960x540 1024x768 1280x720 1440x900 1920x1080; do run $size $size "" & done
run changed 1280x720 'key right 2\nwait 10 polls\n' &
wait
for n in 640x480 960x540 1024x768 1280x720 1440x900 1920x1080 changed; do
    [ "$(cat "$tmp/$n.rc" 2>/dev/null)" = 0 ] || fail "$n: the run failed: $(tail -2 "$tmp/$n.err")"
    ! grep '^\[INFO\] menu: problem' "$tmp/$n/adeline.log" || fail "$n: the menu traced a problem"
    f=""
    for f in "$tmp/$n/frames"/*.png; do :; done
    [ -s "$f" ] || fail "$n: no frame"
    mv "$f" "$tmp/$n.png"
done
canvas() { sed -n 's/^\[INFO\] menu: init .*logical=\([0-9x]*\).*/\1/p' "$tmp/$1/adeline.log" | tail -1; }
while read -r size want; do
    got=$(canvas "$size")
    [ "$got" = "$want" ] || fail "$size: the menu is laid out on '$got', want $want"
done <<'EOF'
640x480 640x480
960x540 960x540
1024x768 640x480
1280x720 960x540
1440x900 960x600
1920x1080 960x540
EOF
grep -q '^\[INFO\] menu: set resolution=' "$tmp/changed/adeline.log" || fail "the resolution did not change"

[ -z "${KEEP_FRAMES:-}" ] || cp "$tmp"/*.png "$KEEP_FRAMES"
python3 - "$REPO/scripts/dev" "$tmp" >"$tmp/said" 2>&1 <<'EOF' || fail "$(cat "$tmp/said")"
import sys
sys.path.insert(0, sys.argv[1])
from png_hash import decode

def load(name):
    w, h, n, px = decode("%s/%s.png" % (sys.argv[2], name))
    return w, h, n, px

def white(img):
    w, h, n, px = img
    return sum(1 for i in range(0, len(px), n) if px[i] == px[i + 1] == px[i + 2] and px[i] > 230)

w, h, n, one = load("960x540")
W, H, N, two = load("1920x1080")
assert (W, H, N) == (2 * w, 2 * h, n), "the frames are %dx%d and %dx%d" % (w, h, W, H)
# All but the cursor's row, whose plasma has the screen's own grain and which names the resolution.
seen, off = 0, []
for y in range(h):
    row = one[y * w * n:(y + 1) * w * n]
    want = b"".join(row[x * n:x * n + n] * 2 for x in range(w))
    seen += any(row[x] for x in range(0, len(row), n))
    for k in (0, 1):
        if two[(2 * y + k) * W * n:(2 * y + k + 1) * W * n] != want:
            off.append(y)
assert seen > 200, "only %d rows hold anything" % seen
assert off and off[-1] - off[0] < 50, "1920x1080 is not 960x540 doubled: rows %s" % sorted(set(off))
share = white(load("1280x720")) / float(white((w, h, n, one)))
assert 1.4 < share < 2.1, "at 1280x720 the letters hold %.2f times the white of 960x540, want about 1.78" % share
EOF
pass "the menu fits six screens, 1920x1080 is 960x540 doubled, and a new resolution lays it out again"
