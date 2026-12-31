#!/usr/bin/env bash
# `--game lba1 --body <n>`: every body of an LBA1 install loads and draws, and what can't be is
# refused with a reason instead of crashing or booting LBA2.
#
# The made-up bodies of the host test (tests/lba1_body) pin what the loader builds; this is the
# game's own BODY.HQR, all of it, through the engine that ships. A picture has the body from four
# sides, one to a quarter, so a body that draws has something in each.
#
# Needs an LBA1 install besides LBA2's: LBA1_GAME_DIR, the folder with FILE3D.HQR in it. It is
# only read. The damaged files are copies.
# Tier: medium
TESTNAME=lba1_body
. "$(dirname "$0")/lib.sh"
precheck

dir="${LBA1_GAME_DIR:-}"
[ -n "$dir" ] || skip "LBA1_GAME_DIR unset"
[ -f "$dir/BODY.HQR" ] && [ -f "$dir/RESS.HQR" ] && [ -f "$dir/FILE3D.HQR" ] \
    || skip "no BODY.HQR, RESS.HQR and FILE3D.HQR in $dir"
command -v python3 >/dev/null 2>&1 || skip "python3 required"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

view() { # view <game dir> <n> <picture>
    ctl --user-dir "$tmp/user" --game lba1 --game-dir "$1" --body "$2" --screenshot "$3" --exit \
        >"$tmp/out.txt" 2>&1 </dev/null
}

# --- every body of the file ----------------------------------------------------------------------
# An HQR starts with the offsets of its entries, and the last one is the end of the file.
bodies=$(python3 - "$dir/BODY.HQR" <<'PY'
import struct, sys
hqr = open(sys.argv[1], "rb").read()
table = struct.unpack("<%dI" % (struct.unpack_from("<I", hqr)[0] // 4), hqr[: struct.unpack_from("<I", hqr)[0]])
print(*[i for i, at in enumerate(table[:-1]) if at])
PY
) || fail "BODY.HQR has no table of entries"

drawn=0
for n in $bodies; do
    view "$dir" "$n" "$tmp/$n.png" || fail "body $n: $(tail -1 "$tmp/out.txt")"
    grep -q "Body $n of BODY.HQR: [0-9]* points in [0-9]* groups" "$tmp/out.txt" \
        || fail "body $n: the log doesn't say what it is: $(tail -1 "$tmp/out.txt")"
    [ "$n" != 1 ] || grep -q ': 180 points in 19 groups, 230 polygons, 21 lines, 5 spheres' "$tmp/out.txt" \
        || fail "Twinsen isn't what he should be: $(grep 'Body 1 ' "$tmp/out.txt")"
    drawn=$((drawn + 1))
done
[ "$drawn" -ge 100 ] || fail "BODY.HQR has only $drawn bodies"

python3 - "$REPO/scripts/dev" "$tmp" $bodies <<'PY' || fail "a picture isn't of a body (above)"
import sys
sys.path.insert(0, sys.argv[1])
import png_hash
bad = 0
for n in sys.argv[3:]:
    w, h, c, px = png_hash.decode("%s/%s.png" % (sys.argv[2], n))
    stride = w * c
    for q in range(4):
        x0, y0 = q % 2 * w // 2, q // 2 * h // 2
        rows = (px[y * stride + x0 * c:y * stride + (x0 + w // 2) * c] for y in range(y0, y0 + h // 2))
        lit = sum(1 for r in rows for i in range(0, len(r), c) if any(r[i:i + 3]))
        if lit < 200:
            print("body %s: %d pixels in quarter %d" % (n, lit, q))
            bad = 1
sys.exit(bad)
PY

# It leaves its log behind and nothing else: no config, no remembered game folder.
left=$(cd "$tmp/user" && find . -type f ! -name 'adeline*.log')
[ -z "$left" ] || fail "a picture of a body wrote $left"

# --- what is refused, and why ----------------------------------------------------------------------
refused() { # refused <what> <words of the reason> <args...>
    local what="$1" words="$2" rc
    shift 2
    rm -f "$tmp/no.png"
    ctl --user-dir "$tmp/user" --screenshot "$tmp/no.png" --tick 1 --exit "$@" >"$tmp/out.txt" 2>&1 </dev/null
    rc=$?
    [ "$rc" = 1 ] || [ "$rc" = 2 ] || fail "$what: exit $rc: $(tail -1 "$tmp/out.txt")"
    grep -qF -- "$words" "$tmp/out.txt" || fail "$what: no '$words' in: $(tail -2 "$tmp/out.txt")"
    [ ! -e "$tmp/no.png" ] || fail "$what: a picture all the same"
}
refused "a game there isn't" "takes lba2 or lba1" --game lba3 --game-dir "$dir" --body 1
refused "a body without its game" "--game lba1" --game-dir "$LBA2_GAME_DIR" --body 1
refused "playing LBA1" "doesn't play lba1" --game lba1 --game-dir "$dir"
refused "no folder, with LBA2's in the environment" "needs --game-dir" --game lba1 --body 1
refused "LBA2's folder" "FILE3D.HQR" --game lba1 --game-dir "$LBA2_GAME_DIR" --body 1
refused "LBA1's folder without --game" "$dir" --game-dir "$dir"
refused "a body that is no number" "takes the number" --game lba1 --game-dir "$dir" --body Twinsen
refused "a body there isn't" "no entry 9999" --game lba1 --game-dir "$dir" --body 9999

# --- damaged files ----------------------------------------------------------------------------------
mkdir "$tmp/bad"
cp "$dir/RESS.HQR" "$dir/FILE3D.HQR" "$tmp/bad/"
head -c 9000 "$dir/BODY.HQR" >"$tmp/bad/BODY.HQR"
refused "a file cut short" "no entry 100 that can be read" --game lba1 --game-dir "$tmp/bad" --body 100
# Packed bytes that ask for what comes before the body's first: the flags of its first eight blocks.
python3 - "$dir/BODY.HQR" "$tmp/bad/BODY.HQR" <<'PY' || fail "could not damage a copy of BODY.HQR"
import struct, sys
hqr = bytearray(open(sys.argv[1], "rb").read())
hqr[struct.unpack_from("<I", hqr, 1 * 4)[0] + 10] = 0
open(sys.argv[2], "wb").write(hqr)
PY
refused "a damaged body" "Entry 1 of" --game lba1 --game-dir "$tmp/bad" --body 1

pass "$drawn bodies drawn, and 10 things refused"
