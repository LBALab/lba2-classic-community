#!/usr/bin/env bash
# A save made with the cutscene bars in, or part way in, loads with both of them, at any resolution.
#
# A save keeps the clip window's top and bottom rows, which are what the bars stand on, at the
# save's own height. The load has to set both for the current height (#405): once the top is at 40
# the bars count as in and nothing sets the window again, so a bar lost there is missing for the
# rest of the cutscene. A player meets it in an autosave, which is written on entering a scene and
# holds the bars when a cutscene goes on into it, as the spell at the lighthouse does into the
# Esmers' arrival.
#
# Three saves of one scene, made at 640x480: no bars, bars part way in, bars in. Each is loaded
# into the game in progress at 640x480 and at 1280x720, in an order where what the running game
# shows is never what the save holds. Measured: the black rows at the top and at the bottom of the
# picture. Without bars there must be none, the view reaching the last row whatever the save's own
# height was.
# Tier: small
TESTNAME=cinema_load
. "$(dirname "$0")/lib.sh"
precheck
software_renderer
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# play <user folder> <WxH> <script>
play() {
    ctl --user-dir "$(engine_path "$tmp/$1")" --language English --resolution "$2" --fixed-dt 16 \
        --load "$SAVE" --exec "$3" --tick 120 --exit >"$tmp/$1.out" 2>&1 </dev/null \
        || fail "$1: the run failed: $(tail -2 "$tmp/$1.out")"
}

play make 640x480 "wait 10; savebug none; cinema 1; wait 15; savebug part; wait 40; savebug in"
for s in none part in; do
    [ -s "$tmp/make/save/bugs/$s.lba" ] || fail "the save '$s' was not written"
done

# The picture 2 ticks after each load is the scene's first: a full redraw, which leaves the clip
# window as the load set it. Frames after it go on with the slide of the save made part way in, so
# its missing bottom bar shows on this one, or for as long as a line of dialogue keeps it up.
script() { # script <pictures folder>
    local s
    for s in in none part in; do printf 'loadbug %s; wait 2; screenshot %s/%s.png; wait 10; ' "$s" "$1" "$s"; done
}
pids=""
for r in 640x480 1280x720; do
    mkdir -p "$tmp/$r/save"
    cp -r "$tmp/make/save/bugs" "$tmp/$r/save/bugs"
    play "$r" "$r" "$(script "$(engine_path "$tmp/$r")")" &
    pids="$pids $!"
done
for p in $pids; do wait "$p" || exit 1; done

# black_rows <png>: how many rows are black all across, from the top and from the bottom
black_rows() {
    python3 - "$REPO/scripts/dev" "$1" <<'EOF' | tr -d '\r'
import sys
sys.path.insert(0, sys.argv[1])
from png_hash import decode
w, h, ch, px = decode(sys.argv[2])
row = w * ch
black = [all(not any(px[y * row + c:(y + 1) * row:ch]) for c in range(min(ch, 3))) for y in range(h)]
print((black + [False]).index(False), (black[::-1] + [False]).index(False))
EOF
}

for r in 640x480 1280x720; do
    for s in none part in; do
        [ -s "$tmp/$r/$s.png" ] || fail "$r: no picture of '$s'"
        read -r top bottom <<<"$(black_rows "$tmp/$r/$s.png")"
        case $s in
            none) ok=$((top == 0 && bottom == 0)) want="none" ;;
            part) ok=$((top > 5 && top < 40 && bottom == top)) want="two of the same height, under 40 rows" ;;
            in) ok=$((top == 40 && bottom == 40)) want="40 and 40 rows" ;;
        esac
        [ "$ok" = 1 ] || fail "$r, the save '$s': bars of $top and $bottom rows, expected $want"
    done
done

pass "bars in, part way in and none load as they were saved, at 640x480 and 1280x720"
