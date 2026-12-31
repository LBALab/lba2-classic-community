#!/usr/bin/env bash
# The pad's own menu buttons, which no binding moves (Bindings_SetMenu, INPUT_BINDINGS.CPP): in both
# menus A confirms and B goes back, on a Nintendo pad the other way round, as its A is on the right,
# and Start opens the game menu.
#
#   1. Title, play, the menu, Options and back to play by A, B and Start, in each menu.
#   2. The same with nothing bound on the pad, which used to leave no way in and no way to choose.
#   3. The same with Menus on A, and on a Nintendo pad.
#   4. B at the title does what Esc does there, and does not start the game.
#
# A button held through a menu opening or closing is tests/input_bindings/test_input_menu_buttons.cpp's.
# Tier: medium
TESTNAME=menu_pad_buttons
. "$(dirname "$0")/lib.sh"
precheck
export LC_ALL=C

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

SOUTH=1024 EAST=1025 START=1030 UP=1035 # K_GAMEPAD_* (KEYBOARD_KEYS.H)
RUNS=()
boot() { # boot <name> <menu_system> <script>, with lba2.cfg lines in CFG
    local d="$tmp/$1"
    mkdir -p "$d"
    seed_menu_save_dir "$d" returning
    printf '%b' "$CFG" >"$d/lba2.cfg"
    printf 'menutrace 1\nmenu_system %d\n%b' "$2" "$3" >"$tmp/$1.cfg"
    ctl --user-dir "$(engine_path "$d")" --language English --resolution 640x480 --no-autosave --fixed-dt 16 \
        --boot title --exec-file "$(engine_path "$tmp/$1.cfg")" --tick 60 --exit >"$tmp/$1.out" 2>"$tmp/$1.err" </dev/null
    echo $? >"$tmp/$1.rc"
}
run() {
    while [ "$(jobs -rp | wc -l)" -ge 4 ]; do sleep 0.05; done
    RUNS+=("$1")
    boot "$@" &
}
# A `waitfor` that is not met stops the run with an error, so reaching the end is the check.
walk() { # walk <options menu's wait> <confirm> <back>
    printf '%s' "waitfor title\nkey $2 3\nwaitfor play\nwait 20\nkey $START 3\nwaitfor title\nwait 4 polls\n\
key $UP 2\nwait 6 polls\nkey $UP 2\nwaitfor cursor Options Menu\nkey $2 3\n$1\nwait 4 polls\nkey $3 3\n\
waitfor title\nwait 4 polls\nkey $3 3\nwaitfor play\n"
}

NONE="WinMode: 1\n"
for ((i = 0; i < 36; i++)); do NONE="${NONE}Gamepad$i: 0\nGamepad${i}_2: 0\n"; done
for m in "0 original waitfor gamemenu" "1 new waitfor menu Options"; do
    read -r system name opened <<<"$m"
    CFG="" run "${name}" "$system" "$(walk "$opened" $SOUTH $EAST)"
    CFG="$NONE" run "${name}_unbound" "$system" "$(walk "$opened" $SOUTH $EAST)"
    # Menus on A, which must still confirm and not go back as well.
    CFG="WinMode: 1\nGamepad8: 0\nGamepad8_2: 0\nGamepad10: $SOUTH\n" run "${name}_menus_on_a" "$system" "$(walk "$opened" $SOUTH $EAST)"
    CFG="" run "${name}_nintendo" "$system" "devices pad nintendo\n$(walk "$opened" $EAST $SOUTH)"
    CFG="" run "${name}_esc" "$system" "waitfor title\nkey esc 3\nwait 40 polls\nonscreen\nexit\n"
    CFG="" run "${name}_b" "$system" "waitfor title\nkey $EAST 3\nwait 40 polls\nonscreen\nexit\n"
done
wait

for n in "${RUNS[@]}"; do
    [ "$(cat "$tmp/$n.rc" 2>/dev/null)" = 0 ] || fail "$n: the run failed: $(tail -2 "$tmp/$n.err")"
done
for m in original new; do
    b=$(grep -h 'cursor\|gone\|closing' "$tmp/${m}_b.out" "$tmp/${m}_b.err" | tail -1)
    e=$(grep -h 'cursor\|gone\|closing' "$tmp/${m}_esc.out" "$tmp/${m}_esc.err" | tail -1)
    [ "$b" = "$e" ] || fail "$m: B at the title shows '$b', Esc '$e'"
done
pass "A confirms, B goes back and Start opens the menu in both menus, with nothing bound and on a Nintendo pad"
