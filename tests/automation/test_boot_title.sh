#!/usr/bin/env bash
# --boot: a harness run that starts as a player does, at the title menu, driven by a script.
#
#   1. --boot title with a returning player's save folder stops at the title: `waitfor title`
#      holds, and every Down moves the cursor one row (the first one too: `title` holds only
#      once the menu takes keys), wrapping from Quit to Resume Game.
#   2. Resume Game from the title loads the current save and plays: the tick budget counts
#      from there, and the run ends on it at exit 0 in the save's cube.
#   3. New Game from the title starts a new game, through the intro, with nothing in hand.
#   4. --boot logos shows both logos first and still reaches the title.
#   5. --boot with --load is refused: the title is where the game gets picked.
# Tier: medium
TESTNAME=boot_title
. "$(dirname "$0")/lib.sh"
precheck
need_save
software_renderer
export LC_ALL=C

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# boot <name> <script text> <args...>: a returning player's folder (a current save and a
# named one), the script as --exec-file.
boot() {
    local d="$tmp/$1" text=$2
    shift 2
    rm -rf "$d"
    mkdir -p "$d"
    seed_menu_save_dir "$d" returning
    printf '%b' "$text" >"$tmp/$(basename "$d").cfg"
    ctl --user-dir "$(engine_path "$d")" --language English --resolution 640x480 --vsync on \
        --fixed-dt 16 --exec-file "$(engine_path "$tmp/$(basename "$d").cfg")" "$@" \
        >"$tmp/$(basename "$d").out" 2>"$tmp/$(basename "$d").err" </dev/null
}
onscreen() { sed -n 's/^\[control\] onscreen: //p' "$tmp/$1.out" | paste -sd'|' -; }

# --- 1. the title's rows -----------------------------------------------------------------------
step='key down 2\nwait 4 polls\nonscreen\n'
boot rows "waitfor title\nonscreen\n$step$step$step$step$step""exit\n" --boot title --tick 50 --exit \
    || fail "the title walk failed: $(tail -2 "$tmp/rows.err")"
got=$(onscreen rows)
want="title, cursor Resume Game|title, cursor New Game|title, cursor Load Game|title, cursor Options Menu|title, cursor Quit|title, cursor Resume Game"
[ "$got" = "$want" ] || fail "rows: '$got', want '$want'"

# --- 2. Resume Game ----------------------------------------------------------------------------
boot resume 'waitfor title\nkey enter 2\nwaitfor play\nstatus\n' --boot title --tick 30 \
    --dump-state "$(engine_path "$tmp/resume.json")" --exit || fail "Resume Game failed: $(tail -2 "$tmp/resume.err")"
grep -q '^\[control\] Island: 0  Cube: 42 ' "$tmp/resume.out" || fail "Resume Game did not play the save's cube 42"
[ -f "$tmp/resume.json" ] || fail "Resume Game: the tick budget did not end the run with its dump"

# --- 3. New Game -------------------------------------------------------------------------------
# Short of the opening scene's dialogue, which a headless run cannot dismiss on its own.
boot new 'waitfor title\nkey down 2\nwaitfor cursor New Game\nkey enter 2\nwaitfor play\n' \
    --boot title --verbose --tick 20 --dump-state "$(engine_path "$tmp/new.json")" --exit \
    || fail "New Game failed: $(tail -2 "$tmp/new.err")"
grep -q "modal: PlayAcf 'INTRO'" "$tmp/new.err" || fail "New Game did not play the intro"
[ "$(jget "$tmp/new.json" "d['inventory']['magic_level']")" = 0 ] || fail "New Game: not a new game"

# --- 4. the logos ------------------------------------------------------------------------------
boot logos 'waitfor title\nonscreen\nexit\n' --boot logos --tick 20 --exit \
    || fail "--boot logos failed: $(tail -2 "$tmp/logos.err")"
[ "$(onscreen logos)" = "title, cursor Resume Game" ] || fail "--boot logos: '$(onscreen logos)'"

# --- 5. refused --------------------------------------------------------------------------------
boot refused 'exit\n' --boot title --load "$(engine_path "$LBA2_TEST_SAVE")" --tick 2 --exit
[ $? = 2 ] || fail "--boot with --load was not refused"
grep -q -- '--boot: starts at the title menu, so it takes no --load' "$tmp/refused.err" \
    || fail "--boot with --load did not say why"

pass
