#!/usr/bin/env bash
# With cam_obstruct on, a building beside the camera that the near clip cuts open is looked down on until it is whole, though it hides nothing of the hero.
#
# The exterior draws no polygon with a corner nearer than 3000 units to the eye, so a building
# the camera stands next to shows as whichever of its walls are further off, with the rest of it
# open. The obstruction search does not see it: it looks along the line from the hero to the
# eye, and the building is beside that line. On the town square of Citadel Island, walking west
# from the small park, the camera goes past the shop with the striped awning like that.
#
# On that walk the extra pitch (`obs` in the trace) should come once and go once, by no more
# than an ease's step in a frame, with the player's own pitch untouched and the hero in view
# throughout. While he stands beside the shop it should hold still. And on a walk with nothing
# beside the camera there should be none of it.
#
# The search is asked on every frame of the first walk too, and its answer there is nothing: an
# engine that only searches keeps the extra at 0 all the way.
#
# What the building looks like is not asked here. That the pitch is the one that clears the clip
# is what tests/camera/test_followcam_near.cpp checks.
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: medium
TESTNAME=followcam_near
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

shop="$(mktemp)"; open="$(mktemp)"
trap 'rm -f "$shop" "$open"' EXIT

# walk <log> <cube> <x> <y> <z> <facing>: stand until the camera has come round behind
# him, and a second more, then walk ahead
walk() {
    cam_run "$1" "$CAM_PLAIN; cam_obstruct 1" \
        --exec-at 20 "cube $2" \
        --exec-at 60 "teleport $3 $4 $5 $6" \
        --exec-at 300 "input up 220" --tick 580
}

walk "$shop" 42 10752 250 2560 3328
walk "$open" 48 13312 3500 9216 512

# "<extra standing by the shop> <how far that moved over the last second of standing> <largest
# extra on the walk> <extra at the end> <times it turned round> <largest change in a frame>
# <frames hidden> <pitches of the player's own>"
read -r stood stirred most last turns jump hidden pitches <<< "$(cam_tsv "$shop" | awk '
    NR == 1 { for (i = 1; i <= NF; i++) col[$i] = i; next }
    NR > 100 {
        o = $col["obs"]; n = NR - 1
        if (n == 240) { stood = lo = hi = o }
        if (n > 240 && n < 300) { if (o < lo) lo = o; if (o > hi) hi = o }
        if (n >= 300 && o > most) most = o
        if (n > 100) {
            d = o - last
            if (d > jump) jump = d
            if (-d > jump) jump = -d
            if (d * way < 0) turns++
            if (d != 0) way = d
        }
        if ($col["hid"] != 0) hidden++
        if (!($col["alpha"] in seen)) { seen[$col["alpha"]] = 1; pitches++ }
        last = o
    }
    END { print stood + 0, hi - lo, most + 0, last + 0, turns + 0, jump + 0, hidden + 0, pitches + 0 }')"

[ "$most" -ge 100 ] \
    || fail "walking past the shop the extra pitch reached only $most: the building is left cut open"
[ "$stood" -gt 0 ] && [ "$stirred" -eq 0 ] \
    || fail "standing beside the shop the extra was $stood and moved by $stirred over the last second"
[ "$last" -eq 0 ] && [ "$turns" -eq 1 ] \
    || fail "past the shop the extra ended at $last, having turned round $turns time(s): it should come once and go once"
[ "$jump" -le 40 ] \
    || fail "the extra changed by $jump units in one frame: a cut, not an ease"
[ "$hidden" -eq 0 ] && [ "$pitches" -eq 1 ] \
    || fail "past the shop the hero was hidden on $hidden frame(s) and the player's pitch took $pitches values"

read -r walked raised <<< "$(cam_tsv "$open" | awk '
    NR == 1 { for (i = 1; i <= NF; i++) col[$i] = i; next }
    NR > 100 { walked += $col["moving"] == 1; raised += $col["obs"] != 0 }
    END { print walked + 0, raised + 0 }')"

[ "$walked" -ge 100 ] || fail "the walk in the open moved the hero on only $walked frame(s)"
[ "$raised" -eq 0 ] \
    || fail "with nothing beside the camera the extra was up on $raised frame(s)"

pass "beside the shop the extra stood at $stood without stirring, went to $most on the walk past it, at most $jump a frame, and back to $last in one go, the hero in view and the player's pitch untouched; none of it on $walked frames of walking in the open"
