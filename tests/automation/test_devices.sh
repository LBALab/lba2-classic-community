#!/usr/bin/env bash
# `devices` says what the game thinks is plugged in, and pretends otherwise on request.
#
# The menu decides what to show by the pad and the mouse, and one machine has one of each at
# most. The pretending is how a fixture, or a person with an Xbox pad, sees the menu a Switch
# pad, a phone or a bare keyboard gets. lib.sh hides every physical pad, so a run starts with
# none here whatever is plugged into the machine.
#
# How SDL places a real pad, and which of two pads is followed, is host-tested
# (tests/platform).
#
# Tier: small
TESTNAME=devices
. "$(dirname "$0")/lib.sh"
precheck

out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT

ctl_headless --exec "devices
devices pad playstation
devices pad nintendo
devices pad xbox
devices pad other
devices mouse none
devices real
devices pad none
devices mouse present
devices pad dreamcast
devices mouse trackball
devices pad" --tick 2 --exit >"$out/log" 2>&1 || fail "engine exit $?"

grep -o 'devices: .*\|Usage: devices.*' "$out/log" | awk '!seen[$0 NR]++' >"$out/got"
want() { grep -qF -- "$1" "$out/got" || {
    cat "$out/got" >&2
    fail "no line '$1'"
}; }
want "devices: pad none, mouse"
want "devices: pad playstation (pretend), mouse"
want "devices: pad nintendo (pretend), mouse"
want "devices: pad xbox (pretend), mouse"
want "devices: pad other (pretend), mouse none"
want "devices: pad none (pretend), mouse present"
want "devices: no pad kind 'dreamcast'"
want "devices: no mouse answer 'trackball'"
want "Usage: devices"
pass "what is plugged in is reported, pretended and put back"
