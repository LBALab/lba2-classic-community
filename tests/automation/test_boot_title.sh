#!/usr/bin/env bash
# --boot: a harness run that starts as a player does, at the title menu, driven by a script.
#
#   1. --boot title with a returning player's save folder stops at the title: `waitfor title`
#      holds, and every Down moves the cursor one row (the first one too: `title` holds only
#      once the menu takes keys), wrapping from Quit to Resume Game. With no save, as on a fresh
#      install, it stops there too, on New Game, after both logos. The menu is the new one, with
#      Twinsun behind it, in Zilla Slab Bold.
#   2. Resume Game from the title loads the current save and plays: the tick budget counts
#      from there, and the run ends on it at exit 0 in the save's cube.
#   3. New Game from the title starts a new game, through the intro, with nothing in hand, and
#      the script turns the opening scene's two dialogue pages with `waitfor dialog` and a key
#      each, so play goes on past the dialogue to the end of the budget. A key armed for a
#      much later poll holds none of the conditions up.
#   4. --boot logos shows both logos first and still reaches the title.
#   5. --boot with --load is refused: the title is where the game gets picked; so is --demo,
#      whose ticks are all the attract reel's.
#   6. `waitfor play` does not hold before a game has ticked: one run waits on it from startup
#      while another picks Resume Game, and it goes on in the save's cube.
#   7. A run whose scripts end at the title without starting a game or `exit` fails, saying
#      so, rather than cycling the title and its attract reel until it is killed.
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
# named one; none for a name that starts with fresh), the script as --exec-file.
boot() {
    local d="$tmp/$1" text=$2
    shift 2
    rm -rf "$d"
    mkdir -p "$d"
    case "$(basename "$d")" in fresh*) seed_menu_save_dir "$d" fresh ;; *) seed_menu_save_dir "$d" returning ;; esac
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
want="menu Game menu, cursor Resume Game|menu Game menu, cursor New Game|menu Game menu, cursor Load Game|menu Game menu, cursor Options Menu|menu Game menu, cursor Quit|menu Game menu, cursor Resume Game"
[ "$got" = "$want" ] || fail "rows: '$got', want '$want'"

boot fresh "waitfor title\nonscreen\n$step$step$step""exit\n" --boot logos --verbose --tick 50 --exit \
    || fail "a fresh install's title walk failed: $(tail -2 "$tmp/fresh.err")"
want="menu Game menu, cursor New Game|menu Game menu, cursor Options Menu|menu Game menu, cursor Quit|menu Game menu, cursor New Game"
[ "$(onscreen fresh)" = "$want" ] || fail "a fresh install: '$(onscreen fresh)', want '$want'"

while read -r key want; do
    tr -d '\r' <"$tmp/fresh/lba2.cfg" | grep -qx "$key: $want" || fail "a fresh install's lba2.cfg does not hold $key: $want"
done <<<"MenuSystem 1
MenuBackground 2
MenuFont 1"

# --- 2. Resume Game ----------------------------------------------------------------------------
boot resume 'waitfor title\nkey enter 2\nwaitfor play\nstatus\n' --boot title --tick 30 \
    --dump-state "$(engine_path "$tmp/resume.json")" --exit || fail "Resume Game failed: $(tail -2 "$tmp/resume.err")"
grep -q '^\[control\] Island: 0  Cube: 42 ' "$tmp/resume.out" || fail "Resume Game did not play the save's cube 42"
[ -f "$tmp/resume.json" ] || fail "Resume Game: the tick budget did not end the run with its dump"

# --- 3. New Game -------------------------------------------------------------------------------
# The opening scene's dialogue opens about 4 seconds in (tick ~245 at 16 ms) and waits for a key.
page='waitfor dialog\nonscreen\nkey space 2\n'
# An F13 armed for far later must not hold up the conditions: only a key asked for now does.
boot new "key 104 1 1000000\nwaitfor title\nkey down 2\nwaitfor cursor New Game\nkey enter 2\n$page${page}waitfor play\nonscreen\n" \
    --boot title --verbose --tick 300 --dump-state "$(engine_path "$tmp/new.json")" --exit \
    || fail "New Game failed: $(tail -2 "$tmp/new.err")"
grep -q "modal: PlayAcf 'INTRO'" "$tmp/new.err" || fail "New Game did not play the intro"
grep -q "modal: Dial(text=0," "$tmp/new.err" || fail "New Game: the opening dialogue never opened"
[ "$(onscreen new)" = "dialog|dialog|play" ] || fail "New Game: onscreen said '$(onscreen new)', want 'dialog|dialog|play'"
# The second Space is armed once page two is written, not straight after the first: a key
# armed but not down yet keeps a condition from holding.
polls=$(sed -n 's/^\[control\] key: scancode 44 for 2 poll(s) after 0 (now \([0-9]*\))$/\1/p' "$tmp/new.out" | paste -sd' ' -)
read -r first second more <<<"$polls"
[ -n "$second" ] && [ -z "$more" ] && [ $((second - first)) -gt 10 ] || fail "New Game: Space armed at polls '$polls', want two, page two well after page one"
[ "$(jget "$tmp/new.json" "d['inventory']['magic_level']")" = 0 ] || fail "New Game: not a new game"

# --- 4. the logos ------------------------------------------------------------------------------
boot logos 'waitfor title\nonscreen\nexit\n' --boot logos --tick 20 --exit \
    || fail "--boot logos failed: $(tail -2 "$tmp/logos.err")"
[ "$(onscreen logos)" = "menu Game menu, cursor Resume Game" ] || fail "--boot logos: '$(onscreen logos)'"

# --- 5. refused --------------------------------------------------------------------------------
boot refused 'exit\n' --boot title --load "$(engine_path "$LBA2_TEST_SAVE")" --tick 2 --exit
[ $? = 2 ] || fail "--boot with --load was not refused"
grep -q -- '--boot: starts at the title menu, so it takes no --load' "$tmp/refused.err" \
    || fail "--boot with --load did not say why"
boot refused_demo 'exit\n' --boot title --demo --tick 2 --exit
[ $? = 2 ] || fail "--boot with --demo was not refused"
grep -q -- '--boot: starts at the title menu, so it takes no --demo' "$tmp/refused_demo.err" \
    || fail "--boot with --demo did not say why"

# --- 6. waitfor play waits for a game ----------------------------------------------------------
boot play 'waitfor play\nonscreen\nstatus\nexit\n' --boot title \
    --exec 'waitfor title; key enter 2' --tick 30 --exit \
    || fail "waitfor play from startup failed: $(tail -2 "$tmp/play.err")"
[ "$(onscreen play)" = "play" ] || fail "waitfor play held at '$(onscreen play)', not in play"
grep -q '^\[control\] Island: 0  Cube: 42 ' "$tmp/play.out" || fail "waitfor play went on before the save's cube"

# --- 7. done at the title ----------------------------------------------------------------------
boot idle 'waitfor title\nkey down 2\n' --boot title --tick 20 --exit
[ $? = 0 ] && fail "a --boot run that ended at the title passed"
grep -q -- '--boot: the scripts are done and no game started' "$tmp/idle.err" \
    || fail "a --boot run that ended at the title did not say why: $(tail -2 "$tmp/idle.err")"

pass
