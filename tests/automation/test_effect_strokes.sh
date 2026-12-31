#!/usr/bin/env bash
# The rain and the particles outdoors are as thick, of the screen, as at 480 lines
# (ExtFov_StrokeNow in SOURCES/EXTFOV.H, used by RAIN.CPP, FLOW.CPP and POF.CPP).
#
# Each effect's pixels are those that change when `hide` leaves it out of the same frame.
#
#   1. Rain at 640x480 is one pixel thick: no two-by-two block of it is anywhere.
#   2. At 1920x1080 nearly all of it is in such a block, and there is rain to look at.
#   3. A particle is two pixels square at 640x480 and five at 1920x1080.
#   4. With `gfx_fov 0`, at 1920x1080 both are the 1997 pixels.
# Tier: medium
TESTNAME=effect_strokes
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "python3 needed to read the frames"
software_renderer
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# run <size> <ExteriorFov> <rain|flow> <hidden: 0|1>
run() {
    local d="$tmp/$1-$2-$3-$4" hide="hide rain $4"
    mkdir -p "$d/user" "$d/f"
    printf 'MenuSystem: 0\nExteriorFov: %d\n' "$2" >"$d/user/lba2.cfg"
    cp "$SAVE" "$d/s.LBA"
    {
        if [ "$3" = rain ]; then
            printf 'wait 10\ncube 49\nwait 150\n'
        else
            printf 'wait 10\ncube 42\nhide rain 1\nwait 60\nspawn flow 0 on 0 up 1200 age 300\n'
            hide="hide flow all $4"
        fi
        printf '%s\nframedump %s\nwait 1\nframedump off\nexit\n' "$hide" "$(engine_path "$d/f")"
    } >"$d/keys.cfg"
    ctl --user-dir "$(engine_path "$d/user")" --language English --resolution "$1" --no-autosave --fixed-dt 16 \
        --load "$(engine_path "$d/s.LBA")" --exec-file "$(engine_path "$d/keys.cfg")" --tick 400 --exit \
        >"$d/out" 2>"$d/err" </dev/null
    echo $? >"$d/rc"
}
for view in "640x480 1" "1920x1080 1" "1920x1080 0"; do
    for what in rain flow; do
        # shellcheck disable=SC2086 # a size and a setting
        run $view $what 0 &
        # shellcheck disable=SC2086
        run $view $what 1 &
    done
    wait
done
for d in "$tmp"/*x*-*; do
    [ "$(cat "$d/rc")" = 0 ] || fail "${d##*/} exited $(cat "$d/rc"): $(tail -3 "$d/err")"
done

python3 - "$tmp" <<'PY' || fail "see above"
import glob, struct, sys, zlib
tmp = sys.argv[1]
def png(path):
    """Width, bytes a pixel, rows of an unfiltered 8-bit picture."""
    data = open(path, "rb").read(); at = 8; idat = b""
    while at < len(data):
        n, kind = struct.unpack(">I4s", data[at:at + 8]); body = data[at + 8:at + 8 + n]; at += 12 + n
        if kind == b"IHDR": w, h, depth, colour = struct.unpack(">IIBB", body[:10])
        elif kind == b"IDAT": idat += body
    assert depth == 8
    bpp = {0: 1, 2: 3, 3: 1, 6: 4}[colour]; raw = zlib.decompress(idat); step = w * bpp; rows = []; prev = bytearray(step)
    for y in range(h):
        kind = raw[y * (step + 1)]; row = bytearray(raw[y * (step + 1) + 1:(y + 1) * (step + 1)])
        if kind:
            for i in range(step):
                a = row[i - bpp] if i >= bpp else 0; b = prev[i]; c = prev[i - bpp] if i >= bpp else 0
                if kind == 1: p = a
                elif kind == 2: p = b
                elif kind == 3: p = (a + b) // 2
                else: p = min((abs(b - c), 0, a), (abs(a - c), 1, b), (abs(a + b - 2 * c), 2, c))[2]
                row[i] = (row[i] + p) & 255
        rows.append(bytes(row)); prev = row
    return w, bpp, rows
def pixels(view, what):
    (w, bpp, a), (_, _, b) = (png(sorted(glob.glob("%s/%s-%s-%d/f/*.png" % (tmp, view, what, h)))[0]) for h in (0, 1))
    return {(i // bpp, y) for y, (r, s) in enumerate(zip(a, b)) if r != s for i in range(w * bpp) if r[i] != s[i]}
def in_blocks(m, n):
    """The part of the pixels that an n by n block of them covers."""
    held = set()
    for x, y in m:
        block = {(x + i, y + j) for i in range(n) for j in range(n)}
        if block <= m: held |= block
    return len(held) / float(len(m))
bad = 0
def check(ok, what):
    global bad
    print(("ok: " if ok else "WRONG: ") + what)
    bad |= not ok
for view, thick, dot in (("640x480-1", 0, 2), ("1920x1080-1", 1, 5), ("1920x1080-0", 0, 2)):
    rain, flow = pixels(view, "rain"), pixels(view, "flow")
    check(len(rain) > 100, "%s: %d pixels of rain" % (view, len(rain)))
    part = in_blocks(rain, 2) if rain else -1
    check(part > 0.95 if thick else 0 <= part < 0.05, "%s: %.3f of the rain is two pixels thick" % (view, part))
    check(len(flow) >= dot * dot, "%s: %d pixels of particles" % (view, len(flow)))
    part = in_blocks(flow, dot) if flow else -1
    check(part > 0.8, "%s: %.3f of the particles is in blocks of %d" % (view, part, dot))
    part = in_blocks(flow, dot + 1) if flow else -1
    check(part < 0.6, "%s: %.3f of them is in larger ones, where two overlap" % (view, part))
sys.exit(bad)
PY
pass "rain and particles outdoors keep their share of the screen"
