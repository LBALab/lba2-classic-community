#!/usr/bin/env bash
# Holding the stick turns the camera at the stick's speed and the stick's way, whatever Twinsen is
# doing under it.
#
# The orbit is an offset from his facing, and while the player drives it the lerp is tight on the
# target. With cam_world_anchor 0 his turn moves that target too, faster than the stick does, so
# without care the camera goes his way against a held stick, and at the sum of the two with it. The
# stick is held while he turns left, then right, and the camera's speed is compared with the same
# push over a hero who stands still. The follow-through after it is part of the orbit and has to
# match as well.
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: medium
TESTNAME=followcam_orbit_turning
. "$(dirname "$0")/lib.sh"
. "$(dirname "$0")/camlib.sh"
cam_precheck

log="$(mktemp)"
trap 'rm -f "$log"; _lib_cleanup' EXIT

# drive <left|right|none> <cam_world_anchor> -- the stick held right for 40 polls in the middle of
# the turn. Prints "<slowest> <fastest> <after> <hero>": the camera's signed steps while it was
# held, once the lerp had caught up; how far it went in the 20 frames after; how far he turned
# meanwhile.
drive() {
    local turn=()
    [ "$1" = none ] || turn=(--exec-at 50 "input $1 160")
    cam_run "$log" "$CAM_PLAIN; cam_world_anchor $2" ${turn[@]+"${turn[@]}"} \
        --exec-at 100 "stick 32767 0 40" --tick 180
    cam_tsv "$log" | awk '
        function signed(d) { if (d > 2048) d -= 4096; if (d < -2048) d += 4096; return d }
        NR == 1 { for (i = 1; i <= NF; i++) col[$i] = i; next }
        !first && $col["orbit"] == 1 { first = NR }
        first && NR >= first + 8 && NR < first + 40 {
            s = $col["step"]
            if (!n++) lo = hi = s
            if (s < lo) lo = s
            if (s > hi) hi = s
            hero += signed($col["heroBeta"] - was)
        }
        first && NR >= first + 40 && NR < first + 60 { after += $col["step"] }
        { was = $col["heroBeta"] }
        END { print lo + 0, hi + 0, after + 0, hero + 0 }'
}

fails=""
for anchor in 0 1; do
    read -r lo hi after hero <<< "$(drive none "$anchor")"
    [ "$lo" -gt 0 ] && [ "$lo" -eq "$hi" ] && [ "$after" -gt 0 ] && [ "$hero" -eq 0 ] \
        || fail "cam_world_anchor $anchor: over a standing hero the stick turned the camera by $lo to $hi a frame and $after after it (hero $hero): nothing to compare with"
    stood="$lo $hi $after"

    for turn in left right; do
        read -r lo hi after hero <<< "$(drive "$turn" "$anchor")"
        [ "${hero#-}" -ge 700 ] || fail "the hero turned $turn only $hero units under the stick: nothing for it to lose against"
        [ "$lo $hi $after" = "$stood" ] \
            || fails="$fails; cam_world_anchor $anchor, turning $turn: $lo to $hi a frame and $after after it"
    done
done

[ -z "$fails" ] || fail "the hero's turn reached the camera under a held stick (standing: $stood as slowest, fastest, after)$fails"

pass "the held stick turns the camera by $hi a frame and $after after it, over a hero standing or turning either way, with cam_world_anchor 0 and 1"
