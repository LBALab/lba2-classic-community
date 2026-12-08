#!/usr/bin/env bash
# scene_keep: a scene walked back into through a zone resumes as it was left (#538).
#
# The original starts every scene afresh (ChangeCube: ClearScene, then LoadScene from the scene
# file), so a scene walked back into puts its people back at their authored start. With
# scene_keep on, the scene left through a change-of-scene zone is kept (ChangeCube, OBJECT.CPP) and
# resumes on the way back in, unless a game variable its scripts read changed while it was away.
#
# Test: the issue's crossing, Citadel Island's scenes 42 and 49. From a save in 42, Twinsen walks
# north through the zone into 49, turns and walks back into 42. Object 4 walks a track in 42; the
# fixture reads where it is just before he leaves and just after he is back.
#   off (scene_keep 0, the original): it is back at its start, thousands of units away.
#   on (scene_keep 1): it carries on from where it was left. Entering 49 sets game variable 165,
#     which no script of 42 reads, so that does not stop it.
#   on, with the chapter (game variable 253, which 42's scripts read) changed while in 49:
#     42 starts afresh, as the original does.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=scene_keep
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"

trip() { # rules, extra console line while in 49 -> "<cube at 34> <cube at 88> <how far object 4 is from where it was left> <resumed?>"
    local rules="$1" away="$2" dir out extra=()
    dir="$(mktemp -d)"
    cp "$SAVE" "$dir/s.LBA"
    mkdir "$dir/user"
    out="$dir/out.txt"
    [ -z "$away" ] || extra=(--exec-at 52 "$away")
    # North (beta 0) through scene 42's zone into 49 at x 9844, then back south through 49's
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 20 \
        --exec "${rules}skipmodals 1; godmode 1; cubetrace 1" \
        --exec-at 5 "teleport 9844 1500 31700 0" --exec-at 12 "key up 30 0" \
        --exec-at 34 "dumpstate $(engine_path "$dir/left.json")" \
        "${extra[@]}" \
        --exec-at 55 "teleport 9844 1500 700 2048" --exec-at 60 "key up 30 0" \
        --exec-at 88 "dumpstate $(engine_path "$dir/back.json")" \
        --tick 90 --exit >"$out" 2>&1
    python3 -c "
import json, math, sys
a = json.load(open(sys.argv[1] + '/left.json')); b = json.load(open(sys.argv[1] + '/back.json'))
p = [o for o in a['actors'] if o['index'] == 4][0]; q = [o for o in b['actors'] if o['index'] == 4][0]
print(a['scene']['cube'], b['scene']['cube'], int(math.hypot(q['x'] - p['x'], q['z'] - p['z'])), end=' ')
" "$dir" 2>/dev/null
    grep -q "scene 42 resumed as it was left" "$out" && echo 1 || echo 0
    rm -rf "$dir"
}

fails=""
for arm in "off|scene_keep 0; |" "on|scene_keep 1; |" "on, chapter changed|scene_keep 1; |vargame 253 2"; do
    name="${arm%%|*}"
    rest="${arm#*|}"
    rules="${rest%%|*}"
    away="${rest#*|}"
    got="$(trip "$rules" "$away")"
    read -r c1 c2 dist resumed <<<"$got"
    if [ "${c1:-}" != 42 ] || [ "${c2:-}" != 42 ]; then
        fails="$fails
  $name: wanted Twinsen in 42, through 49 and back in 42, got '$got' (cubes, distance, resumed)"
        continue
    fi
    case "$name" in
    on)
        [ "$resumed" = 1 ] && [ "$dist" -lt 1000 ] || fails="$fails
  $name: wanted 42 resumed, object 4 within 1000 of where it was left, got '$got'" ;;
    *)
        [ "$resumed" = 0 ] && [ "$dist" -gt 3000 ] || fails="$fails
  $name: wanted 42 started afresh, object 4 back at its start, got '$got'" ;;
    esac
done

[ -z "$fails" ] || fail "a scene walked back into:$fails"
pass "42 resumes as it was left with scene_keep, starts afresh without it or once a variable it reads changed"
