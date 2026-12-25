#!/usr/bin/env bash
# The new menu's game menu (SOURCES/OPTIONS/, docs/plan/MENU_PLAN.md): the main menu, at the title
# and over a game, with `menu_system` on lba2cc. It takes the choice and MainGameMenu carries it
# out, as for today's menu, so most arms run both menus and compare.
#
#   1. At the title the rows are today's, in today's order, with a current save, without one and
#      with no save at all, and Down wraps. Esc there puts the cursor on Quit and leaves nothing.
#   2. Resume Game from either menu gives the same game: the state dumps match.
#   3. New Game asks, on No, when the current save or the autosave is newer than every named one; No and Esc start
#      nothing, Yes starts the intro. With a named save as new, or no current save,
#      nothing is asked.
#   4. Load Game opens its page (test_menu_load_game.sh); Esc there comes back on Load Game, Enter
#      loads the save.
#   5. Over a game: Save Game is offered, Esc goes back to play, and the game after it is the one
#      today's menu gives; a pad does the same. A setting stepped in Options, a page of the same menu, holds, and Esc
#      from Options is back on Options Menu. Save Game opens its page, and the save is written.
#   6. Left alone for a minute the title plays the attract reel, and a key brings the menu back; a
#      minute with a key now and then does not. A cheat code typed over a game works, as on
#      today's menu, and one typed after the reel does nothing.
#   7. menu_system turned back to Original in the console, over Options, puts today's title up.
#   8. Quit leaves, exit code 0.
# Tier: big
TESTNAME=menu_game_menu
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "python3 needed to compare the state dumps"
software_renderer
export LC_ALL=C
LBA2_TEST_SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$LBA2_TEST_SAVE" ] || skip "fixture save missing: $LBA2_TEST_SAVE"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# boot <name> <original|lba2cc> <returning|saved|autosave|named|none> <script> [args]: a run from the title.
# returning: the current save is newer than the named one; saved: the named one is newer; autosave: the autosave is newer than both; named:
# there is only the named one, so no Resume Game; none: a fresh install.
boot() {
    local d="$tmp/$1" sys=0 how=$3 text=$4
    [ "$2" = lba2cc ] && sys=1
    local name=$1
    shift 4
    rm -rf "$d"
    mkdir -p "$d"
    seed_menu_save_dir "$d" returning
    case "$how" in
    named) rm "$d/save/current.lba" ;;
    none) rm "$d/save/current.lba" "$d/save/Anon1.LBA" ;;
    returning) touch -t 202001010000 "$d/save/Anon1.LBA" ;;
    saved) touch -t 202001010000 "$d/save/current.lba" ;;
    autosave) # a game over: the autosave is the only trace of the later play
        cp "$d/save/current.lba" "$d/save/autosave.lba"
        touch -t 202001010000 "$d/save/current.lba"
        touch -t 202001020000 "$d/save/Anon1.LBA"
        ;;
    esac
    printf 'menutrace 1\nmenu_system %d\n%b' "$sys" "$text" >"$tmp/$name.cfg"
    ctl --user-dir "$(engine_path "$d")" --language English --resolution 640x480 --vsync on \
        --fixed-dt 16 --boot title --exec-file "$(engine_path "$tmp/$name.cfg")" "$@" \
        >"$tmp/$name.out" 2>"$tmp/$name.err" </dev/null
    echo $? >"$tmp/$name.rc"
}
# The runs share nothing, so they go four at a time; `settle` waits for them all and says which
# one failed, since a `fail` in the background would stop only itself.
RUNS=()
run() {
    while [ "$(jobs -rp | wc -l)" -ge 4 ]; do sleep 0.05; done
    RUNS+=("$1")
    boot "$@" &
}
settle() {
    local n
    wait
    for n in "${RUNS[@]}"; do
        [ "$(cat "$tmp/$n.rc" 2>/dev/null)" = 0 ] || fail "$n: the run failed: $(tail -2 "$tmp/$n.err")"
        [ -s "$tmp/$n/adeline.log" ] || fail "$n: no log to read"
        ! grep '\[INFO\] menu: problem' "$tmp/$n/adeline.log" || fail "$n: the menu traced a problem"
    done
}
rows() { sed -n 's/^\[control\] onscreen: .*cursor //p' "$tmp/$1.out" | paste -sd, -; }
screens() { sed -n 's/^\[control\] onscreen: //p' "$tmp/$1.out" | paste -sd'|' -; }
traced() { grep -q "\[INFO\] menu: $2" "$tmp/$1/adeline.log"; }

# --- the runs ----------------------------------------------------------------------------------
step='key down 2\nwait 4 polls\nonscreen\n'
for how in returning named none; do
    for sys in original lba2cc; do
        run "rows_${how}_$sys" "$sys" "$how" "waitfor title\nonscreen\n$step$step$step$step$step""exit\n" --tick 20 --exit
    done
done
run esc lba2cc returning 'waitfor title\nkey esc 2\nwaitfor cursor Quit\nkey esc 2\nwait 20 polls\nonscreen\nexit\n' --tick 20 --exit
for sys in original lba2cc; do
    run "resume_$sys" "$sys" returning 'waitfor title\nkey enter 2\nwaitfor play\nstatus\n' --tick 60 \
        --dump-state "$(engine_path "$tmp/resume_$sys.json")" --exit
done
NEW='waitfor title\nkey down 2\nwaitfor cursor New Game\nkey enter 2\nwait 20 polls\n'
run new_no lba2cc returning "${NEW}key enter 2\nwait 20 polls\nonscreen\nkey enter 2\nwait 20 polls\nkey esc 2\nwait 20 polls\nonscreen\nexit\n" --tick 20 --exit
run new_yes lba2cc returning "${NEW}key down 2\nwait 6 polls\nkey enter 2\nwaitfor dialog\nexit\n" --verbose --tick 400 --exit
run new_unasked lba2cc returning "menu_ask_overwrite 0\n${NEW}waitfor dialog\nexit\n" --verbose --tick 400 --exit
run new_saved lba2cc saved "${NEW}waitfor dialog\nexit\n" --verbose --tick 400 --exit
run new_named lba2cc named 'waitfor title\nkey enter 2\nwaitfor dialog\nexit\n' --verbose --tick 400 --exit
run new_none lba2cc none 'waitfor title\nkey enter 2\nwaitfor dialog\nexit\n' --verbose --tick 400 --exit
run new_autosave lba2cc autosave "${NEW}onscreen\nexit\n" --tick 20 --exit
LOAD='waitfor title\nkey down 2\nwaitfor cursor New Game\nkey down 2\nwaitfor cursor Load Game\nkey enter 2\nwait 60 polls\nonscreen\n'
run load_esc lba2cc returning "${LOAD}key esc 2\nwaitfor title\nonscreen\nexit\n" --tick 20 --exit
run load lba2cc returning "${LOAD}key enter 2\nwaitfor play\nstatus\n" --tick 20 --exit
IN='waitfor title\nkey enter 2\nwaitfor play\nwait 20\nkey esc 2\nwaitfor title\nonscreen\n'
for sys in original lba2cc; do
    run "pause_$sys" "$sys" returning "$IN${step}${step}${step}${step}${step}key esc 2\nwaitfor play\n" --tick 120 \
        --dump-state "$(engine_path "$tmp/pause_$sys.json")" --exit
done
up2='key up 2\nwait 4 polls\nkey up 2\nwaitfor cursor Options Menu\n'
run options lba2cc returning "$IN${up2}key enter 2\nwaitfor menu Options\nkey down 2\nwait 6 polls\nkey down 2\nwaitfor cursor Sound\n\
key enter 2\nwaitfor menu Sound\nkey left 2\nwait 6 polls\nkey esc 2\nwaitfor menu Options\nkey esc 2\nwaitfor title\nonscreen\nkey esc 2\nwaitfor play\n" --tick 80 --exit
run save lba2cc returning "input_keyboard 0\n${IN}key up 2\nwait 4 polls\nkey up 2\nwait 4 polls\nkey up 2\nwaitfor cursor Save Game\n\
key enter 2\nwaitfor menu Save game\nwaitfor cursor New save\nkey enter 2\nwaitfor title\nonscreen\nkey esc 2\nwaitfor play\n" --tick 80 --exit
run reel lba2cc returning 'waitfor title\nwait 3800 polls\nkey esc 2\nwaitfor title\nkey 10 2\nwait 8 polls\nkey 18 2\nwait 8 polls\nkey 15 2\nwait 8 polls\nkey 7 2\nwait 20 polls\nonscreen\nexit\n' --tick 20 --exit
stay=""
for _ in 1 2 3; do stay="${stay}wait 1500 polls\nkey down 2\n"; done
run stay lba2cc returning "waitfor title\n${stay}wait 6 polls\nonscreen\nexit\n" --tick 20 --exit
run back lba2cc returning 'waitfor title\nkey up 2\nwait 4 polls\nkey up 2\nwaitfor cursor Options Menu\nkey enter 2\nwaitfor menu Options\nmenu_system 0\nkey esc 2\nwait 40 polls\nonscreen\nexit\n' --tick 20 --exit
run quit lba2cc returning 'waitfor title\nkey up 2\nwaitfor cursor Quit\nkey enter 2\nwait 400 polls\n' --tick 20
# a pad: Down, Up, A, then Start in play and B (K_GAMEPAD_*, KEYBOARD_KEYS.H)
run pad lba2cc returning 'waitfor title\nkey 1036 2\nwaitfor cursor New Game\nkey 1035 2\nwaitfor cursor Resume Game\nkey 1024 2\nwaitfor play\nwait 20\nkey 1030 2\nwaitfor title\nonscreen\nkey 1025 2\nwaitfor play\nonscreen\n' --tick 80 --exit
# G O L D by scancode: `key` has no names for letters
for sys in original lba2cc; do
    run "cheat_$sys" "$sys" returning "${IN}key 10 2\nwait 8 polls\nkey 18 2\nwait 8 polls\nkey 15 2\nwait 8 polls\nkey 7 2\nwait 20 polls\nkey esc 2\nwaitfor play\n" \
        --tick 120 --dump-state "$(engine_path "$tmp/cheat_$sys.json")" --exit
done
settle

# --- 1. the rows -------------------------------------------------------------------------------
for how in returning named none; do
    a=$(rows "rows_${how}_original") b=$(rows "rows_${how}_lba2cc")
    [ -n "$a" ] && [ "$a" = "$b" ] || fail "$how: the rows are '$b', today's '$a'"
done
[ "$(rows rows_returning_lba2cc)" = "Resume Game,New Game,Load Game,Options Menu,Quit,Resume Game" ] \
    || fail "a returning player's rows: '$(rows rows_returning_lba2cc)'"
[ "$(rows rows_none_lba2cc)" = "New Game,Options Menu,Quit,New Game,Options Menu,Quit" ] \
    || fail "a fresh install's rows: '$(rows rows_none_lba2cc)'"
screens rows_returning_lba2cc | grep -q '^menu Game menu' || fail "the new menu did not open at the title"
[ "$(screens esc)" = "menu Game menu, cursor Quit" ] || fail "Esc at the title: '$(screens esc)'"

# --- 2. Resume Game ----------------------------------------------------------------------------
same_state() { # same_state <name>: the two menus' dumps of that name, all the game's own state
    local got
    got=$(python3 - "$tmp/$1_original.json" "$tmp/$1_lba2cc.json" <<'PY'
import json, sys
a, b = (json.load(open(p)) for p in sys.argv[1:3])
game = ["tick", "timer_ref_hr", "throws", "action_resets", "scene", "hero", "camera", "inventory", "actors", "vars", "vars_cube"]
print(" ".join(k for k in game if a[k] != b[k]) or "same")
PY
    ) || fail "$1: could not read the state dumps"
    [ "$got" = same ] || fail "$1: the game differs from today's menu's in: $got"
}
for sys in original lba2cc; do
    grep -q 'Cube: 42 ' "$tmp/resume_$sys.out" || fail "Resume Game on $sys did not play cube 42"
done
same_state resume

# --- 3. New Game -------------------------------------------------------------------------------
[ "$(grep -c 'menu: ask new game' "$tmp/new_no/adeline.log")" = 2 ] || fail "New Game did not ask each time"
traced new_no 'answer no$' && traced new_no 'answer no (esc)' || fail "New Game's question does not start on No, or Esc is not No"
[ "$(screens new_no)" = "menu Game menu, cursor New Game|menu Game menu, cursor New Game" ] || fail "after No: '$(screens new_no)'"
traced new_yes 'answer yes' && grep -q "modal: PlayAcf 'INTRO'" "$tmp/new_yes.err" || fail "Yes did not start a new game"
! traced new_unasked 'ask' && grep -q "modal: PlayAcf 'INTRO'" "$tmp/new_unasked.err" \
    || fail "with menu_ask_overwrite off, New Game asked or started nothing"
! traced new_saved 'ask' || fail "New Game asked though a named save is as new as the play"
traced new_autosave 'ask new game' || fail "New Game did not ask though the autosave is newer than every named save"
! traced new_named 'ask' || fail "New Game asked with no current save"
! traced new_none 'ask' && grep -q "modal: PlayAcf 'INTRO'" "$tmp/new_none.err" \
    || fail "on a fresh install New Game asked, or did not play the intro"

# --- 4. Load Game ------------------------------------------------------------------------------
[ "$(screens load_esc | sed 's/.*|//')" = "menu Game menu, cursor Load Game" ] || fail "Esc from the save list: '$(screens load_esc)'"
traced load_esc 'open page=Load game' || fail "Load Game did not open its page"
grep -q 'Cube: 42 ' "$tmp/load.out" || fail "Load Game did not load the save"

# --- 5. over a game ----------------------------------------------------------------------------
want="Resume Game,New Game,Load Game,Save Game,Options Menu,Quit"
[ "$(rows pause_original)" = "$want" ] && [ "$(rows pause_lba2cc)" = "$want" ] \
    || fail "over a game: '$(rows pause_lba2cc)', today's '$(rows pause_original)'"
same_state pause
[ "$(screens pad)" = "menu Game menu, cursor Resume Game|play" ] || fail "with a pad: '$(screens pad)'"
[ "$(screens options | sed 's/.*|//')" = "menu Game menu, cursor Options Menu" ] || fail "Esc from Options: '$(screens options)'"
tr -d '\r' <"$tmp/options/lba2.cfg" | grep -qx 'MasterVolume: 119' || fail "the volume stepped in Options is not in lba2.cfg"
[ "$(screens save | sed 's/.*|//')" = "menu Game menu, cursor Save Game" ] || fail "after a save: '$(screens save)'"
[ "$(find "$tmp/save/save" -maxdepth 1 -name '*.LBA' | wc -l)" -eq 2 ] || fail "Save Game wrote no new save: $(ls "$tmp/save/save")"

# --- 6. left alone, and the cheats -------------------------------------------------------------
traced reel 'reel' || fail "the title left alone for a minute did not play the reel"
[ "$(screens reel)" = "menu Game menu, cursor Resume Game" ] || fail "after the reel: '$(screens reel)'"
traced cheat_lba2cc 'cheat .* Found' || fail "a cheat code typed over a game was not taken"
same_state cheat
[ "$(jget "$tmp/cheat_lba2cc.json" "d['inventory']")" != "$(jget "$tmp/pause_lba2cc.json" "d['inventory']")" ] \
    || fail "the cheat code gave nothing"
! traced reel 'cheat' || fail "after the reel a cheat code acted on the reel's game"
! traced stay 'reel' || fail "the reel played though keys were pressed"

# --- 7. back to the original -------------------------------------------------------------------
[ "$(screens back)" = "title, cursor Resume Game" ] || fail "menu_system back to Original left '$(screens back)'"

# --- 8. Quit -----------------------------------------------------------------------------------
traced quit 'cursor Quit' || fail "Quit was not reached"

pass "rows as today's, the same game after Resume and Esc, New Game asks only over unsaved play, Load and Save open their pages, reel, Quit"
