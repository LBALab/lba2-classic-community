#!/usr/bin/env bash
# A life script goes on behind an order to a dead object, and behind a question in a demo.
#
# The 1997 interpreter (GERELIFE.CPP) has three slips. SET_DIR_OBJ to a dead object steps over
# the move and not over the byte behind it, the object to follow or the point to circle, and goes
# on at that byte as if it were an instruction. The same instruction clears the flag of a wagon
# that gets another move on the object whose script it is, not on the wagon. And ASK_CHOICE and
# ASK_CHOICE_OBJ leave their operands unread in a demo.
#
# No retail scene is known to show any of them, so the test gives the opening scene (cube 0), and
# the demo's first (193), scripts that do, with scene_asm.py. The byte left behind is 0 each time,
# Twinsen's number or a text's, which as an instruction is END: read wrong, the script stops there
# and never sets the variable behind the order.
#
#   1. Object 3 kills object 2 and has it stay at Twinsen's place, then sets variable 71.
#   2. It makes Twinsen a wagon and takes it back: his flag must be gone.
#   3. In a demo, object 3 asks a question and sets variable 73; object 2 asks one through
#      Twinsen and sets variable 74.
#
# With the fix on all of it happens; with it off, each way a player can (master No, Custom with the
# fix's own row off), none does, the original's.
#
# Local-only (needs the binary, retail data and python3); skips cleanly otherwise.
# Tier: medium
TESTNAME=retail_script_orders
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "no python3"

scenes=""
for f in "$LBA2_GAME_DIR"/[Ss][Cc][Ee][Nn][Ee].[Hh][Qq][Rr]; do [ -f "$f" ] && scenes="$f"; done
[ -n "$scenes" ] || skip "no SCENE.HQR in $LBA2_GAME_DIR"

MANUAL_INTER_FRAME=$((1 << 21)) # COMMON.H

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# A second install, of links (copies on Windows), with its own scenes: as test_scene_asm.sh's.
install="$tmp/install"
mkdir -p "$install"
for f in "$LBA2_GAME_DIR"/*; do
    [ "$f" = "$scenes" ] || ln -s "$f" "$install/" 2>/dev/null
done
[ -n "$(ls -A "$install")" ] || skip "cannot link or copy the game data to a second folder"

cat >"$tmp/orders.txt" <<'EOF'
== object 3
-- life
SET_VAR_CUBE var=70 value=7
KILL_OBJ obj=2
SET_DIR_OBJ obj=2 move=SAME_XZ info3=0
SET_VAR_CUBE var=71 value=7
END
EOF
cat >"$tmp/wagon.txt" <<'EOF'
== object 3
-- life
SET_VAR_CUBE var=70 value=7
SET_DIR_OBJ obj=0 move=WAGON
SET_DIR_OBJ obj=0 move=MANUAL
END
EOF
cat >"$tmp/demo.txt" <<'EOF'
== object 2
-- life
ASK_CHOICE_OBJ obj=0 text=0
SET_VAR_CUBE var=74 value=7
END
== object 3
-- life
SET_VAR_CUBE var=70 value=7
ASK_CHOICE text=0
SET_VAR_CUBE var=73 value=7
END
EOF

play() { # play <scripts> <rules> <cube> <args...>: "<70> <71> <73> <74> <Twinsen's flag>" after a few ticks
    local scripts=$1 rules=$2 cube=$3
    shift 3
    # A user folder of its own: the rules set in one run are kept in its lba2.cfg.
    rm -rf "$tmp/user"
    mkdir "$tmp/user"
    ctl_headless --game-dir "$install" --user-dir "$tmp/user" --fixed-dt 16 --exec "${rules}skipmodals 1; cube $cube" "$@" \
        --tick 20 --dump-state "$tmp/state.json" --exit >"$tmp/out" 2>&1 || {
        echo "the engine failed on $scripts: $(tail -2 "$tmp/out")"
        return
    }
    jget "$tmp/state.json" "'%s %s %s %s %d' % (tuple(d['vars_cube']['nonzero'].get(k, 0) for k in ('70', '71', '73', '74')) + (1 if d['hero']['work_flags'] & $MANUAL_INTER_FRAME else 0,))"
}

fails=""
check() { # check <what> <want> <got>
    [ "$2" = "$3" ] || fails="$fails
  $1: wanted '$2', got '$3'"
}
for scripts in orders wagon demo; do
    cube=0
    demo=()
    [ "$scripts" = demo ] && cube=193 && demo=(--demo)
    python3 "$REPO/scripts/dev/scene_asm.py" "$scenes" --cube "$cube" "$tmp/$scripts.txt" -o "$install/SCENE.HQR" >"$tmp/asm.out" 2>&1 ||
        skip "the scripts do not fit this data's cube $cube: $(head -2 "$tmp/asm.out")"
    for arm in "on|" "master off|fix_retail 0; " "own row off|fix_retail 2; fix_script_orders 0; "; do
        name="${arm%%|*}"
        rules="${arm#*|}"
        # the variable set ahead of the order, the ones behind it, Twinsen's flag
        case "$scripts $name" in
            "orders on") want="7 7 0 0 0" ;;
            orders*) want="7 0 0 0 0" ;;
            "wagon on") want="7 0 0 0 0" ;;
            wagon*) want="7 0 0 0 1" ;;
            "demo on") want="7 0 7 7 0" ;;
            *) want="7 0 0 0 0" ;;
        esac
        check "$scripts, fix $name" "$want" "$(play "$scripts" "$rules" "$cube" ${demo[@]+"${demo[@]}"})"
    done
done

[ -z "$fails" ] || fail "a script's orders (70, 71, 73, 74, the wagon's flag):$fails"
pass "a script goes on behind an order to a dead object and a question in a demo with the fix, not without it"
