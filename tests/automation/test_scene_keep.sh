#!/usr/bin/env bash
# scene_keep: an outdoor scene walked back into resumes as it was left; doors only with scene_keep_indoors (#538).
#
# The original starts every scene afresh (ChangeCube: ClearScene, then LoadScene from the scene
# file), so a scene walked back into puts its people back at their authored start. With
# scene_keep on, an outdoor scene left across its edge is kept (ChangeCube, OBJECT.CPP) and
# resumes on the way back in, unless a game variable its scripts read changed while it was away.
# scene_keep_indoors adds scenes crossed through a door.
#
# Test 1, the issue's crossing, Citadel Island's scenes 42 and 49. From a save in 42, Twinsen walks
# north into 49, turns and walks back into 42. Object 4 walks a track in 42 from its authored start
# (20548, 5639, the same on GOG and the US CD); the fixture reads where it is just before he leaves
# and just after he is back.
#   off (scene_keep 0, the original): it is back at its start.
#   on (scene_keep 1): it carries on from where it was left. Entering 49 sets game variable 165,
#     which no script of 42 reads, so that does not stop it.
#   on, with the chapter (game variable 253, which 42's scripts read) changed while in 49:
#     42 starts afresh, as the original does.
# Test 2, scene 46 to 49 and back. 46 has more objects than bytes after them, so a kept copy read
#   with room asked for the wider native records was refused ("could not be read back"): 46 must
#   resume.
# Test 3, a door: 42 into the house at (17852, 7900), interior 3, and back out.
#   scene_keep_indoors 0: neither scene resumes, as in the original.
#   scene_keep_indoors 1: 42 resumes on the way out.
# Test 4, scene_keep 1 without scene_keep_indoors: 42 into 49 across the edge, into the house off
#   49 (interior 9) and out, back into 42. 49 left by the house's door must not take 42's slot, so
#   42 resumes.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=scene_keep
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"

START_X=20548 # object 4's authored start in 42
START_Z=5639

run() { # out-file, args... : one headless run on a temp copy of the save
    local out="$1" dir
    shift
    dir="$(mktemp -d)"
    cp "$SAVE" "$dir/s.LBA"
    mkdir "$dir/user"
    LBA2_USER_DIR="$dir/user" ctl_headless --load "$dir/s.LBA" --fixed-dt 20 "$@" >"$out" 2>&1
    rm -rf "$dir"
}

trip() { # rules, extra console line while in 49 -> "<cube at 34> <cube at 88> <from where left> <from start> <resumed?>"
    local rules="$1" away="$2" dir out extra=()
    dir="$(mktemp -d)"
    out="$dir/out.txt"
    [ -z "$away" ] || extra=(--exec-at 52 "$away")
    # North (beta 0) through scene 42's zone into 49 at x 9844, then back south through 49's
    # (30 steps of Up carry him some 950 units; the edge is 812 from the first start, 444 from the second)
    run "$out" --exec "${rules}skipmodals 1; godmode 1; cubetrace 1" \
        --exec-at 5 "teleport 9844 1500 31956 0" --exec-at 12 "key up 30 0" \
        --exec-at 34 "dumpstate $(engine_path "$dir/left.json")" \
        "${extra[@]}" \
        --exec-at 55 "teleport 9844 1500 444 2048" --exec-at 60 "key up 30 0" \
        --exec-at 88 "dumpstate $(engine_path "$dir/back.json")" \
        --tick 90 --exit
    python3 -c "
import json, math, sys
a = json.load(open(sys.argv[1] + '/left.json')); b = json.load(open(sys.argv[1] + '/back.json'))
p = [o for o in a['actors'] if o['index'] == 4][0]; q = [o for o in b['actors'] if o['index'] == 4][0]
print(a['scene']['cube'], b['scene']['cube'], int(math.hypot(q['x'] - p['x'], q['z'] - p['z'])),
      int(math.hypot(q['x'] - int(sys.argv[2]), q['z'] - int(sys.argv[3]))), end=' ')
" "$dir" "$START_X" "$START_Z" 2>/dev/null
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
    read -r c1 c2 dist fromstart resumed <<<"$got"
    if [ "${c1:-}" != 42 ] || [ "${c2:-}" != 42 ]; then
        fails="$fails
  $name: wanted Twinsen in 42, through 49 and back in 42, got '$got' (cubes, from where left, from start, resumed)"
        continue
    fi
    case "$name" in
    on)
        [ "$resumed" = 1 ] && [ "$dist" -lt 1000 ] && [ "$fromstart" -gt 300 ] || fails="$fails
  $name: wanted 42 resumed, object 4 within 1000 of where it was left and away from its start, got '$got'" ;;
    *)
        [ "$resumed" = 0 ] && [ "$fromstart" -lt 300 ] || fails="$fails
  $name: wanted 42 started afresh, object 4 back at its start, got '$got'" ;;
    esac
done

# Test 2: 46 east (beta 1024) into 49, back west into 46
tmp="$(mktemp -d)"
run "$tmp/46.txt" --exec "scene_keep 1; skipmodals 1; godmode 1; cubetrace 1; cube 46" \
    --exec-at 10 "teleport 32156 2688 11520 1024" --exec-at 12 "key up 30 0" \
    --exec-at 45 "teleport 644 2688 11520 3072" --exec-at 47 "key up 30 0" \
    --tick 80 --exit
grep -q "scene 46 resumed as it was left" "$tmp/46.txt" || fails="$fails
  46 through 49 and back: wanted 46 resumed, got: $(grep '\[cube\]\|scene_keep' "$tmp/46.txt" | grep -v '^\[control\]' | tr '\n' ' ')"

# Test 3: a door, 42 into interior 3 and back out
for ind in 0 1; do
    run "$tmp/door$ind.txt" --exec "scene_keep 1; scene_keep_indoors $ind; skipmodals 1; godmode 1; cubetrace 1" \
        --exec-at 5 "teleport 17852 250 7900 2048" --exec-at 7 "input up 80" \
        --exec-at 50 "teleport 7100 1024 15600" \
        --tick 60 --exit
    trace="$(grep '^\[INFO\] \[cube\]' "$tmp/door$ind.txt" | sed 's/^\[INFO\] //' | tr '\n' ' ')"
    case "$trace" in
    *": 42 -> 3 "*": 3 -> 42 "*) ;;
    *)
        fails="$fails
  door, scene_keep_indoors $ind: wanted 42 into 3 and back out, got: $trace"
        continue
        ;;
    esac
    if [ "$ind" = 0 ]; then
        case "$trace" in *resumed*) fails="$fails
  door, scene_keep_indoors 0: wanted nothing resumed through a door, got: $trace" ;; esac
    else
        case "$trace" in *"scene 42 resumed"*) ;; *) fails="$fails
  door, scene_keep_indoors 1: wanted 42 resumed on the way out, got: $trace" ;; esac
    fi
done
# Test 4: 42 -> 49 -> house 9 -> 49 -> 42, one scene kept
run "$tmp/route.txt" --exec "scene_keep 1; scene_keep_indoors 0; skipmodals 1; godmode 1; cubetrace 1" \
    --exec-at 5 "teleport 9844 1500 31956 0" --exec-at 12 "key up 30 0" \
    --exec-at 50 "teleport 27900 400 2700 3072" --exec-at 52 "input up 40" \
    --exec-at 100 "teleport 6300 768 4600 1024" --exec-at 102 "input up 40" \
    --exec-at 150 "teleport 9844 1500 444 2048" --exec-at 152 "key up 30 0" \
    --tick 190 --exit
trace="$(grep '^\[INFO\] \[cube\]' "$tmp/route.txt" | sed 's/^\[INFO\] //' | tr '\n' ' ')"
case "$trace" in
*": 42 -> 49 "*": 49 -> 9 "*": 9 -> 49 "*": 49 -> 42 "*"scene 42 resumed"*) ;;
*": 42 -> 49 "*": 49 -> 9 "*": 9 -> 49 "*": 49 -> 42 "*) fails="$fails
  42, 49, house 9, 49, 42 with one scene kept: wanted 42 resumed, got: $trace" ;;
*) fails="$fails
  42, 49, house 9, 49, 42: wanted that route, got: $trace" ;;
esac
rm -rf "$tmp"

[ -z "$fails" ] || fail "a scene walked back into:$fails"
pass "42 resumes across its edge with scene_keep and starts afresh without it or once a variable it reads changed; 46 reads back; a door resumes only with scene_keep_indoors and takes no outdoor scene's slot"
