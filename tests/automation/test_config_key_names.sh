#!/usr/bin/env bash
# lba2.cfg takes a key by name wherever it takes a scancode, and a value that is no key
# leaves the default in place (#61).
#
#   1. A config that names its keys is read as those keys: the binding, the pad's and the
#      console's come back as "<scancode> ; <name>", and nothing is warned about.
#   2. The key named is the one that works: with I_UP on Z, holding Z walks the hero to
#      exactly where the default config's Up walks him.
#   3. A name no key has, a pad button for the console's key and a number past the key
#      table each warn once and give that key's default. The negative one matters most:
#      a poll that looked it up would read far outside that table.
#
# The names themselves, and what a reader of numbers alone gets from the file written,
# are host-tested (tests/key_names, tests/input_bindings).
#
# Local-only (needs retail data + the tracked corpus save). Not in host_quick CI.
# Tier: medium
TESTNAME=config_key_names
. "$(dirname "$0")/lib.sh"
precheck

FIX="$(dirname "$0")/../savegame/corpus/saves/steam_classic_2023/Wannies fragment.LBA"
[ -f "$FIX" ] || skip "fixture missing: $FIX"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

# run <name> <config lines> [args...]: a boot over that config, its output in <name>.txt
run() {
    local name="$1" u="$tmp/$1"
    mkdir -p "$u"
    printf '%b' "$2" > "$u/lba2.cfg"
    shift 2
    ctl --user-dir "$u" --fixed-dt 16 "$@" --exit >"$tmp/$name.txt" 2>&1 ||
        fail "$name: engine exit $? ($(tail -1 "$tmp/$name.txt"))"
}

holds() { # holds <name> <line>...: each line is in the config that run wrote
    local cfg="$tmp/$1/lba2.cfg" line
    shift
    for line in "$@"; do
        tr -d '\r' < "$cfg" | grep -aqxF -- "$line" ||
            fail "want '$line', the config has '$(grep -a "^${line%%:*}:" "$cfg" | tr -d '\r')'"
    done
}

warnings() { grep -ac 'in the config is' "$tmp/$1.txt"; }

# --- 1. names in, the same keys out ----------------------------------------------------
run named 'WinMode: 1\nInput0_1: Z\nInput7_1: enter\nInput7_2: NONE\nInput3_1: 79\nGamepad7: pad-lstick-up\nConsoleToggleKey: GRAVE\n' --tick 2
holds named 'Input0_1: 29 ; Z' 'Input7_1: 40 ; RETURN' 'Input7_2: 0 ; NONE' 'Input3_1: 79 ; RIGHT' \
    'Gamepad7: 1039 ; PAD_LSTICK_UP' 'ConsoleToggleKey: 53 ; GRAVE'
[ "$(warnings named)" = 0 ] || fail "a config with nothing wrong in it warned: $(grep -a 'in the config is' "$tmp/named.txt")"

# --- 2. the key named is the key that works --------------------------------------------
hero() { # hero <name> <config lines> <key>: where holding the key takes him
    run "$1" "$2" --load "$FIX" --exec "skipmodals 1; key $3 90 10" --tick 120 --dump-state "$tmp/$1.json"
    HERO=$(python3 -c "
import json
h = json.load(open('$tmp/$1.json'))['hero']
print(h['x'], h['y'], h['z'], h['beta'], h['gen_anim'])")
    [ -n "$HERO" ] || fail "$1: could not read the hero out of the dump"
}
hero still '' f24 && still="$HERO"
hero up '' up && up="$HERO"
hero z 'WinMode: 1\nInput0_1: Z\n' z && z="$HERO"
[ "$up" != "$still" ] || fail "holding Up did not move the hero, so the next claim proves nothing: '$up'"
[ "$z" = "$up" ] || fail "I_UP bound to Z by name: holding Z gives '$z', the default Up '$up'"

# --- 3. no such key --------------------------------------------------------------------
run wrong 'WinMode: 1\nInput0_1: UPP\nInput0_2: -1\nInput7_1: Z\nGamepad7: 4000\nConsoleToggleKey: PAD_START\n' --tick 2
holds wrong 'Input0_1: 82 ; UP' 'Input0_2: 96 ; KP_8' 'Input7_1: 29 ; Z' 'Gamepad7: 1026 ; PAD_X' \
    'ConsoleToggleKey: 69 ; F12'
[ "$(warnings wrong)" = 4 ] || fail "want 4 warnings, one a bad value, got $(warnings wrong)"

pass "names read as their keys, the key named walks the hero, and 4 bad values gave 4 warnings and 4 defaults"
