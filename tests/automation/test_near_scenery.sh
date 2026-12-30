#!/usr/bin/env bash
# Outdoor walls and ground close to the camera must be drawn, and must not hide Twinsen.
#
# The 1997 game leaves out every polygon of the ground and the scenery with a corner nearer
# than CLIP_NEAR (3000), and paints black from the ground that went to the foot of the picture.
# fix_near_scenery cuts them close to the eye instead and draws the rest (SOURCES/NEARSCENERY.H).
#
# Test, three things:
#   ground  scene 105 with the Auto camera against a slope: with the fix off a black block
#           stands at the foot of the picture, with it on there is none.
#   hero    scene 57, where the race's start banner hangs in front of the camera and he walks
#           out behind it. Drawn whole and solid (near_scenery_cover 0) it hides him, the game
#           loses sight of him and moves the camera; see-through (2, the default) the camera
#           stays where the original's does.
#   actors  every actor's state in that scene is the same with the fix on and off.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise.
# Tier: medium
TESTNAME=near_scenery
. "$(dirname "$0")/lib.sh"
precheck
python3 -c "from PIL import Image" 2>/dev/null || skip "Pillow not installed (pip install Pillow)"

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Wannies fragment.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

run() { # tag rules follow ticks go...
    local tag="$1" rules="$2" follow="$3" ticks="$4"
    shift 4
    mkdir "$work/$tag.user"
    cp "$SAVE" "$work/$tag.LBA"
    LBA2_USER_DIR="$work/$tag.user" ctl_headless --load "$work/$tag.LBA" --fixed-dt 16 --resolution 640x480 \
        --exec "cam_follow $follow; skipmodals 1; godmode 1; $rules" "$@" \
        --tick "$ticks" --screenshot "$work/$tag.png" --dump-state "$work/$tag.json" --exit >"$work/$tag.log" 2>&1
}

SLOPE=(--exec-at 20 "cube 105" --exec-at 45 "teleport 25537 770 4174 1687")
# across the road, behind the banner
BANNER=(--exec-at 20 "behaviour 1; cube 57" --exec-at 60 "input up+left 51" --exec-at 113 "input up 86")
run ground-off "fix_near_scenery 0" 1 90 "${SLOPE[@]}" &
run ground-on "" 1 90 "${SLOPE[@]}" &
run hero-off "fix_near_scenery 0" 0 180 "${BANNER[@]}" &
run hero-solid "near_scenery_cover 0" 0 180 "${BANNER[@]}" &
run hero-see "" 0 180 "${BANNER[@]}" &
wait

for tag in ground-off ground-on hero-off hero-solid hero-see; do
    [ -s "$work/$tag.png" ] && [ -s "$work/$tag.json" ] || fail "the $tag run gave no picture or state: $(tail -3 "$work/$tag.log")"
done

out="$(python3 - "$work" <<'PY'
import json
import sys
from PIL import Image

work = sys.argv[1]


def black(tag):
    im = Image.open("%s/%s.png" % (work, tag)).convert("RGB")
    foot = im.crop((0, im.height * 3 // 4, im.width, im.height))
    return dict((c, n) for n, c in foot.getcolors(1 << 24)).get((0, 0, 0), 0)


state = {t: json.load(open("%s/%s.json" % (work, t))) for t in ("hero-off", "hero-solid", "hero-see")}
bad = []
off, on = black("ground-off"), black("ground-on")
if off < 5000:
    bad.append("fix off: wanted the original's black block at the foot of scene 105, got %d black pixels" % off)
if on > 100:
    bad.append("fix on: %d black pixels are left at the foot of scene 105" % on)

camera = {t: s["camera"] for t, s in state.items()}
if camera["hero-see"] != camera["hero-off"]:
    bad.append("see-through: the camera moved in scene 57, %s, the original's %s" % (camera["hero-see"], camera["hero-off"]))
if camera["hero-solid"] == camera["hero-off"]:
    bad.append("solid: the banner no longer hides him in scene 57, so see-through proves nothing here")
if state["hero-see"]["actors"] != state["hero-off"]["actors"]:
    bad.append("the actors of scene 57 differ with the fix on")
print("; ".join(bad))
PY
)" || fail "could not read the pictures"

[ -z "$out" ] || fail "$out"
pass "ground close to the camera is drawn, and what would hide Twinsen is see-through"
