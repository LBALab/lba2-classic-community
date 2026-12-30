#!/usr/bin/env bash
# The Auto camera starts from its own pitch, after a load and when it takes over from the classic camera, and not from one a scripted shot or the obstruction search left.
#
# A save holds the pitch that was on screen, and not who set it. Two writers put pitches there
# that nobody chose: a scripted shot, and the search the classic camera makes at a recentre, which
# looks down over whatever stands behind the hero. The classic camera gives both back at its next
# recentre. The Auto camera has none, so one it took for the player's tilt would stay until Center
# camera is pressed.
#
# Two saves of the corpus have the search's answer in them: "Island CX" 824 units (72 degrees) and
# "Zeelich" 542, which the player could have tilted to. A third is made here, inside a shot of 758.
# From each the hero walks off, and the pitch has to come down to the resting 300. The place he
# starts from still needs the steep view, so there it has to be there from the first step.
#
# The player's own tilt has to survive a load, or the camera could pass by forgetting everything.
#
# Local-only (needs retail data + the tracked corpus saves). Not in host_quick CI.
# Tier: medium
TESTNAME=followcam_loaded_pitch
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

corpus="$(dirname "$CAM_SAVE")"
work="$(mktemp -d -t lba2-loaded-pitch-XXXXXX)"
trap 'rm -rf "$work"' EXIT

RESTS=300 # DefAlphaCam[0]

# play <name> <first-tick commands> [engine args...]: a settings folder per run, with the Auto
# camera on in its cfg, as for a player who has it on. Scenery is looked over and not
# through (cam_see_past): what stands behind him at the start is scenery.
play() {
    local name="$1" execs="$2"
    shift 2
    mkdir -p "$work/$name"
    [ -f "$work/$name/lba2.cfg" ] || printf 'FollowCamera: 1\nFollowCamSeePast: 0\n' > "$work/$name/lba2.cfg"
    ctl_headless --user-dir "$(engine_path "$work/$name")" --fixed-dt 16 \
        --exec "camtrace 1; skipmodals 1; $execs" "$@" --exit > "$work/$name.log" 2>&1 </dev/null \
        || fail "$name: the run failed: $(tail -2 "$work/$name.log")"
}

# pitches <name>: the camera's own pitch, the pitch drawn, both at the first step and at the last
pitches() {
    cam_tsv "$work/$1.log" | awk '
        NR == 1 { for (i = 1; i <= NF; i++) col[$i] = i; next }
        $col["ext"] == 1 && $col["follow"] == 1 { if (!n++) first = $col["alpha"] " " $col["salpha"]; last = $col["alpha"] " " $col["salpha"] }
        END { if (n) print first, last; else print "none none none none" }'
}

play cx "" --load "$corpus/Island CX.LBA" --exec-at 60 "behaviour 1; input 0x1 300" --tick 380 &
play zeelich "" --load "$corpus/Zeelich.LBA" --exec-at 60 "behaviour 1; input 0x1 300" --tick 380 &
wait || exit 1

read -r _ first_drawn last last_drawn <<< "$(pitches cx)"
[ "$first_drawn" != none ] || fail "no camera trace from Island CX"
[ "$last" -eq "$RESTS" ] && [ "$last_drawn" -eq "$RESTS" ] \
    || fail "Island CX, 72 degrees in the save: after the walk the camera rests at $last and draws $last_drawn, want $RESTS"
[ "$first_drawn" -gt 700 ] \
    || fail "Island CX: the first view after the load is at $first_drawn, and what stands behind him needs over 700"
cx="$first_drawn"

read -r _ first_drawn last last_drawn <<< "$(pitches zeelich)"
[ "$last" -eq "$RESTS" ] \
    || fail "Zeelich, 542 in the save from the search: the camera rests at $last after the walk, want $RESTS"

# From the classic camera to the Auto camera, in the game: the same pitch is in the view.
echo "FollowCamera: 0" > "$work/lba2.cfg"
mkdir -p "$work/switch"; mv "$work/lba2.cfg" "$work/switch/lba2.cfg"
play switch "wait 30; cam_follow 1" --load "$corpus/Island CX.LBA" \
    --exec-at 60 "behaviour 1; input 0x1 300" --tick 380
read -r _ _ last _ <<< "$(pitches switch)"
[ "$last" = "$RESTS" ] \
    || fail "switched on with the search's pitch in the view, the Auto camera rests at $last after the walk, want $RESTS"

# A save made inside a shot. Cube 61 has one on the way up to the School of Magic that holds the
# view, at 758, for as long as he is in its box. The shot stays on
# the trail just outside it too, up to the next one's box, so he is put down well away from both.
play shot "" --exec-at 300 "cube 61" --exec-at 320 "teleport 11775 1380 17935 1024" \
    --exec-at 400 "savebug inshot" --tick 410
[ -s "$work/shot/save/bugs/inshot.lba" ] || fail "no save was made inside the shot"
play out "" --load "$(engine_path "$work/shot/save/bugs/inshot.lba")" \
    --exec-at 100 "behaviour 1; input 0x1 40" --exec-at 160 "input 0x4 30" \
    --exec-at 200 "teleport 5000 3000 6000 1024" --exec-at 280 "input 0x1 60" --tick 500
read -r _ first_drawn last _ <<< "$(pitches out)"
[ "$first_drawn" = 758 ] || fail "the save was not made under the shot: its view is at $first_drawn, want 758"
[ "$last" -eq "$RESTS" ] \
    || fail "out of the shot the save was made in, the camera rests at $last, want $RESTS"

# The player's own tilt, in the game that made the save and in a new one.
play tilt "" --load "$CAM_SAVE" --exec-at 20 "camnudge 0 8 10" --exec-at 60 "savebug tilted" \
    --exec-at 80 "camnudge 0 -8 20" --exec-at 120 "loadbug tilted" --tick 200
tilted="$(cam_col "$work/tilt.log" alpha | sed -n 50p)"
[ "$tilted" -gt $((RESTS + 50)) ] || fail "the nudge did not tilt the camera: pitch $tilted"
read -r _ _ last _ <<< "$(pitches tilt)"
[ "$last" = "$tilted" ] || fail "the player's tilt of $tilted was $last after loading the save made with it"
play again "" --load "$(engine_path "$work/tilt/save/bugs/tilted.lba")" --tick 60
read -r _ _ last _ <<< "$(pitches again)"
[ "$last" = "$tilted" ] || fail "in a new session the player's tilt of $tilted loaded as $last"

pass "Island CX drew $cx where he stands and $RESTS once he had walked off; out of the shot and out of the classic camera $RESTS; the player's tilt stayed $tilted"
