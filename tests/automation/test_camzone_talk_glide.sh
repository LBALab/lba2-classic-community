#!/usr/bin/env bash
# With cam_text_glide on, a glide that runs when somebody speaks goes on behind the text, and a text closed on the way leaves it there.
#
# The route is test_icon_blend_camera.sh's: the Dinofly nest on Citadel Island (cube 49), where
# walking in fires a shot and Zoe says her line (text 951) partway into the blend. The line is
# closed after 30 pictures. With the setting off the blend has as long to go after the line as
# before it. With it on it has gone on for the time the line was up, and carries on from the view
# the last picture of the line showed. Read to its end, it is over.
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: medium
TESTNAME=camzone_talk_glide
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture missing: $SAVE"
case "$(ctl_headless --exec 'help cam_text_glide' --tick 2 --exit 2>/dev/null)" in
    *cam_text_glide*) ;;
    *) skip "binary has no cam_text_glide setting" ;;
esac

work="$(mktemp -d -t lba2-talk-glide-XXXXXX)"
trap 'rm -rf "$work"' EXIT

# talk_run <name> <0|1> <how long the line is up>: prints the milliseconds the blend had left on
# the last step before the line, and on the first after it.
talk_run() {
    LBA2_USER_DIR="$work/user-$1"
    export LBA2_USER_DIR
    mkdir -p "$LBA2_USER_DIR"
    ctl_headless --verbose --load "$SAVE" --fixed-dt 16 \
        --exec "vargame 253 2; vargame 56 5; vargame 62 0; settings_before cam_; cam_follow 1; cam_shot_blend_ms 4000; cam_text_glide $2; skipmodals 0" \
        --exec-at 2 "cube 49" \
        --exec-at 10 "teleport 14600 2000 14300 3363" \
        --exec-at 20 "camtrace 1; input up 4; $3; key esc 2" \
        --tick 150 --exit > "$work/$1.log" 2>&1 || fail "run $1 failed: exit $?"
    grep -q 'Dial(text=951' "$work/$1.log" || fail "run $1: Zoe's line never opened"
    python3 - "$LBA2_USER_DIR/adeline.log" <<'PY' || fail "run $1 could not be read"
import sys
rows = []
for l in open(sys.argv[1], errors="replace"):
    i = l.find("[INFO] [cam] heroBeta")
    if i >= 0:
        t = l[i:].split()
        rows.append(int(t[t.index("blend") + 1]))
start = max(range(len(rows)), key=lambda i: rows[i])
# The line is where the blend loses the most between two steps: with the setting off a step's 16.
at = max(range(start + 1, len(rows)), key=lambda i: rows[i - 1] - rows[i])
print(rows[at - 1], rows[at])
PY
}
one="$(talk_run off 0 "wait 60 polls")" || exit 1
two="$(talk_run on 1 "wait 60 polls")" || exit 1
all="$(talk_run read 1 "waitfor dialog; wait 300 polls")" || exit 1
read -r a b <<< "$one"
[ $((a - b)) -eq 16 ] || fail "setting off: the blend went from $a to $b ms across the line, not on by one step"
read -r a b <<< "$two"
[ "$b" -gt 0 ] && [ $((a - b)) -ge 200 ] && [ $((a - b)) -le 1000 ] \
    || fail "setting on, closed on the way: the blend went from $a to $b ms across the line, not on by the time it was up"
read -r c d <<< "$all"
[ "$c" -gt 0 ] && [ "$d" -eq 0 ] || fail "setting on, read to its end: the blend went from $c to $d ms across the line, not to its end"
pass "a line closed on the way took the blend from $a to $b ms and left it running, read to its end it was over, and with the setting off it waited"
