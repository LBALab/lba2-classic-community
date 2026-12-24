#!/usr/bin/env bash
# The mouse camera ends where the pointer put it: a drag turns the view by the pointer's travel,
# no further and no less.
#
# The stick springs back to centre, so its orbit eases out once it is let go
# (test_followcam_release.sh). A pointer does not: no motion only says that it is still. Eased out
# like the stick, a paused drag coasts on and a flick lands past where the pointer stopped. And the
# orbit's lerp trails the pointer, so an orbit that merely stopped with it would fall short.
#
# At sensitivity 4 and divisor 4 a pixel is a unit of angle, so the camera's travel can be compared
# with the pixels sent. The stick's push in the same place is the instrument check: there the
# camera has to go on after the last frame it was held.
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: medium
TESTNAME=followcam_mouse
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

log="$(mktemp)"
trap 'rm -f "$log"; _lib_cleanup' EXIT

MOUSE="cam_mouse 1; cam_mouse_drag 1; cam_mouse_x 4; cam_mouse_div 4"

# travel <from row> <to row> -- how far the camera turned over those traced frames, signed.
travel() {
    cam_col "$log" step | awk -v from="$1" -v to="$2" 'NR >= from && NR <= to { t += $1 } END { print t + 0 }'
}

# settled <row> -- how many frames after that one the camera still moved.
settled() {
    cam_col "$log" step | awk -v from="$1" 'NR > from && $1 != 0 { last = NR } END { print last ? last - from : 0 }'
}

fails=""
check() { # check <what> <pixels sent> <last driven tick>
    local got after
    got="$(travel 55 400)"
    after="$(settled "$3")"
    [ "$got" -eq "$2" ] || fails="$fails; $1: $2 pixels turned the camera by $got"
    [ "$after" -le 6 ] || fails="$fails; $1: still moving $after frames after the pointer stopped"
}

# A drag, then the pointer held still with the button down.
cam_run "$log" "$MOUSE" --exec-at 60 "mouse 20 0 20 2" --exec-at 80 "mouse 0 0 60 2" --tick 160
check "a paused drag" 400 80

# A flick, the button let go with the last of the motion; the other way, and fast.
cam_run "$log" "$MOUSE" --exec-at 60 "mouse -60 0 4 2" --tick 130
check "a flick" -240 64

# A slow hand: some motion on every fourth frame. With the pitch assist's hold off, only what the
# orbit still owes keeps the camera's update going, down to its last units.
slow=()
for t in 60 64 68 72 76 80 84 88; do
    slow+=(--exec-at "$t" "mouse 18 0 1 2")
done
cam_run "$log" "$MOUSE; cam_manual_hold 0; $CAM_PLAIN" "${slow[@]}" --tick 150
check "a slow drag" 144 89

# With the anchor off the hero's turn moves the target the camera is landing on. The nudge before he
# turns puts the camera on hold, so what it turns by is the drag alone.
cam_run "$log" "$MOUSE; $CAM_PLAIN; cam_world_anchor 0" \
    --exec-at 40 "camnudge 1 0 1" --exec-at 50 "input left 100" --exec-at 60 "mouse 20 0 20 2" --tick 130
check "a drag over a turning hero" 400 80

[ -z "$fails" ] || fail "the camera did not end where the pointer put it$fails"

cam_run "$log" "" --exec-at 60 "stick 32767 0 20" --tick 130
coast="$(settled 80)"
[ "$coast" -ge 5 ] || fail "instrument check: the stick's follow-through lasted $coast frames, so a coasting mouse would not have been seen"

pass "a paused drag, a flick, a slow drag and a drag over a turning hero each turned the camera by the pixels sent (the stick goes on for $coast frames)"
