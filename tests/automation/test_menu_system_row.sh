#!/usr/bin/env bash
# The Menu system row (docs/plan/MENU_PLAN.md, open question 19): the last row of today's Options and
# of the new menu's Language and interface. Choosing it in either menu goes to the other at once, on
# the same row, so one more press goes back.
#
#   1. From play: today's Options, the new menu, today's again, then out. Play goes on, and lba2.cfg
#      holds the menu chosen last.
#   2. Left in the new menu, Esc goes by the hub to play, and the Menus key then opens the new menu.
#   3. From the title: the same way there, and leaving Options is on the new menu's title.
#   4. From the new menu's title: Original goes to today's Options, and leaving that is on today's
#      title.
#   5. A pad and Left do what Enter does.
#   6. What each menu draws after a switch is what it draws when opened on its own.
# Tier: medium
TESTNAME=menu_system_row
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "python3 needed to compare the frames"
software_renderer
export LC_ALL=C
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# boot <name> <play|title> <menu_system> <script>: the runs share nothing, so they go together.
RUNS=()
boot() {
    local d="$tmp/$1" from=(--load "$(engine_path "$SAVE")")
    mkdir -p "$d"
    if [ "$2" = title ]; then
        seed_menu_save_dir "$d" returning
        from=(--boot title)
    fi
    printf 'menutrace 1\nmenu_system %d\n%b' "$3" "$4" >"$tmp/$1.cfg"
    ctl --user-dir "$(engine_path "$d")" --language English --resolution 640x480 --vsync on --no-autosave \
        --fixed-dt 16 "${from[@]}" --exec-file "$(engine_path "$tmp/$1.cfg")" --tick 400 --exit \
        >"$tmp/$1.out" 2>"$tmp/$1.err" </dev/null
    echo $? >"$tmp/$1.rc"
}
run() {
    while [ "$(jobs -rp | wc -l)" -ge 4 ]; do sleep 0.05; done
    RUNS+=("$1")
    boot "$@" &
}
cfg_is() { # cfg_is <run> <value>
    tr -d '\r' <"$tmp/$1/lba2.cfg" | grep -qx "MenuSystem: $2" \
        || fail "$1: lba2.cfg does not hold MenuSystem: $2 ($(grep MenuSystem "$tmp/$1/lba2.cfg"))"
}
traced() { grep -c "^\[INFO\] menu: $2" "$tmp/$1/adeline.log"; }

# Today's Options opens on its first row, and Up goes round to the last, Menu system. The new page's
# last row is reached the same way. A `waitfor` that is not met stops the run with an error.
ROW='waitfor cursor Menu system'
NEW="waitfor menu Language and interface\n$ROW\n"
OLD="waitfor gamemenu\n$ROW: Original\n"
TODAY="key 61 3\nwaitfor cursor Return to the game\nkey up 2\n$OLD"
# `screenshot` does not reach a menu's frames; `framedump` does, and the last one is kept.
SHOT() {
    mkdir -p "$tmp/$1"
    printf 'wait 150 polls\nframedump %s\nwait 4 polls\nframedump off' "$(engine_path "$tmp/$1")"
}

run there_back play 0 "wait 60\n${TODAY}key enter 2\n${NEW}key enter 2\n${OLD}key esc 2\nwaitfor play\nwait 20\n"
run there play 0 "wait 60\n${TODAY}key enter 2\n${NEW}key esc 2\nwaitfor menu Options\nkey esc 2\nwaitfor play\nkey 61 3\nwaitfor menu Options\nkey esc 2\nwaitfor play\n"
run title_new title 0 "waitfor title\nkey up 2\nwait 4 polls\nkey up 2\nwaitfor cursor Options Menu\nkey enter 2\nwaitfor gamemenu\nwait 4 polls\nkey up 2\n${OLD}key enter 2\n${NEW}key esc 2\nwaitfor menu Options\nkey esc 2\nwaitfor title\nwait 4 polls\nonscreen\nexit\n"
run title_old title 1 "waitfor title\nkey up 2\nwait 4 polls\nkey up 2\nwaitfor cursor Options Menu\nkey enter 2\nwaitfor menu Options\nkey enter 2\nwaitfor menu Language and interface\nkey up 2\n${NEW}key enter 2\n${OLD}key esc 2\nwaitfor title\nwait 4 polls\nonscreen\nexit\n"
run left play 1 "wait 60\nkey 61 3\nwaitfor menu Options\nkey enter 2\nwaitfor menu Language and interface\nkey up 2\n${NEW}key left 2\n${OLD}key esc 2\nwaitfor play\n"
# On a pad X chooses in today's menu, as bound, and A in both (K_GAMEPAD_*, KEYBOARD_KEYS.H).
run pad play 0 "wait 60\n${TODAY}key 1026 2\n${NEW}key 1024 2\n${OLD}key esc 2\nwaitfor play\n"
run frames_switched play 0 "wait 60\n${TODAY}key enter 2\n${NEW}$(SHOT new_switched)\nkey enter 2\n${OLD}$(SHOT old_switched)\nkey esc 2\nwaitfor play\n"
run frames_new play 1 "wait 60\nkey 61 3\nwaitfor menu Options\nkey enter 2\nwaitfor menu Language and interface\nkey up 2\n${NEW}$(SHOT new_alone)\nkey esc 2\nwaitfor menu Options\nkey esc 2\nwaitfor play\n"
run frames_old play 0 "wait 60\n${TODAY}$(SHOT old_alone)\nkey esc 2\nwaitfor play\n"
wait
for n in "${RUNS[@]}"; do
    [ "$(cat "$tmp/$n.rc" 2>/dev/null)" = 0 ] || fail "$n: the run failed: $(tail -2 "$tmp/$n.err")"
    ! grep '^\[INFO\] menu: problem' "$tmp/$n/adeline.log" || fail "$n: the menu traced a problem"
done

cfg_is there_back 0
[ "$(traced there_back 'open page=Language and interface')" = 1 ] || fail "there_back: the new menu did not open once"
[ "$(traced there_back 'close menu, back to the original')" = 1 ] || fail "there_back: the new menu did not hand back once"
cfg_is there 1
cfg_is title_new 1
cfg_is title_old 0
cfg_is left 0
cfg_is pad 0
grep -q 'cursor Resume Game' "$tmp/title_new.out" "$tmp/title_new.err" "$tmp/title_new/adeline.log" || fail "title_new: leaving Options is not on the title"
opened=$(sed -n 's/^\[INFO\] menu: open page=//p' "$tmp/title_new/adeline.log" | paste -sd, -)
case "$opened" in "Options,Language and interface,"?*) ;; *) fail "title_new: the pages opened were '$opened', not the row's page and then the new title" ;; esac
[ "$(traced title_old 'close menu, back to the original')" = 1 ] || fail "title_old: the new menu did not hand back once"

# Everything but the cursor row, whose plasma moves; the help has typed itself out by then.
for d in new_switched new_alone old_switched old_alone; do
    f=""
    for f in "$tmp/$d"/*.png; do :; done
    [ -s "$f" ] || fail "no frame of $d"
    mv "$f" "$tmp/$d.png"
done
for k in new:46,258,550,51 old:46,378,550,51; do
    m=${k%%:*} mask=${k#*:}
    a=$(python3 "$REPO/scripts/dev/png_hash.py" "$tmp/${m}_switched.png" --exclude "$mask") || fail "no frame of $m after a switch"
    b=$(python3 "$REPO/scripts/dev/png_hash.py" "$tmp/${m}_alone.png" --exclude "$mask") || fail "no frame of $m on its own"
    [ -n "${KEEP_FRAMES:-}" ] && cp "$tmp/${m}"_*.png "$KEEP_FRAMES"
    [ "$a" = "$b" ] || fail "the $m menu after a switch is not drawn as when opened on its own"
done

pass "the row goes to the other menu and back from play and the title, by key and pad, and lba2.cfg keeps the choice"
