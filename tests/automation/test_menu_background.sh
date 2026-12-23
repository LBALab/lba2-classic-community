#!/usr/bin/env bash
# The new menu's Background (MenuBackground, SOURCES/OPTIONS/): it takes the place of the title's
# picture, and never of a scene. Off is black, so the top left corner says which one is behind the
# menu, whichever way the menu was come to.
#
#   1. Black: the title of a fresh install and with a save; a page of Options over it; the new menu
#      come to from today's Options there; the title after the attract reel, from the title and from
#      a game; the title after its resolution changed.
#   2. The scene: the game menu over a game, and Options from play.
#   3. With Picture, the title has the 1997 picture; with Twinsun, neither that nor black, and the
#      same frame in two runs.
#   4. From start-up on, with Off, no frame shows the picture: the menu fades in on its own
#      background; the same as the reel ends. Nor does a resolution change show the scene of the game the reel replaced.
# Tier: medium
TESTNAME=menu_background
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "python3 needed to read the frames"
software_renderer
export LC_ALL=C
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# boot <name> <fresh|returning|play> <menu_background> <menu_system> <script>: from the title of a fresh
# install or of one with a save, or from the save in play. The last frame shown is the one looked at.
RUNS=()
boot() {
    local d="$tmp/$1" from=(--boot title)
    mkdir -p "$d/frames" "$d/save"
    [ "$2" = returning ] && seed_menu_save_dir "$d" returning
    [ "$2" = play ] && from=(--load "$(engine_path "$SAVE")")
    printf 'menutrace 1\nmenu_system %d\nmenu_background %d\n%bwait 12 polls\nframedump %s\nwait 3 polls\nframedump off\nexit\n' \
        "$4" "$3" "$5" "$(engine_path "$d/frames")" >"$tmp/$1.cfg"
    ctl --user-dir "$(engine_path "$d")" --language English --resolution 640x480 --vsync on --no-autosave \
        --fixed-dt 16 "${from[@]}" --exec-file "$(engine_path "$tmp/$1.cfg")" --tick 600 --exit \
        >"$tmp/$1.out" 2>"$tmp/$1.err" </dev/null
    echo $? >"$tmp/$1.rc"
}
run() {
    while [ "$(jobs -rp | wc -l)" -ge 4 ]; do sleep 0.05; done
    RUNS+=("$1")
    boot "$@" &
}
T='waitfor title\n'
TO_OPTIONS="key up 2\nwait 4 polls\nkey up 2\nwaitfor cursor Options Menu\nkey enter 2\n"
OPTIONS="$T$TO_OPTIONS"
REEL='key 225 20\nwait 3 polls\nkey 7 6\nwait 60 polls\nkey esc 4\nwaitfor title\n' # Shift+D
OFF=3
mkdir "$tmp/start" "$tmp/resized" "$tmp/reel_end"
run startup fresh $OFF 1 "framedump $(engine_path "$tmp/start")\n${T}wait 20 polls\nframedump off\n"
run fresh fresh $OFF 1 "$T"
run returning returning $OFF 1 "$T"
run page returning $OFF 1 "${OPTIONS}waitfor menu Options\n"
run from_today returning $OFF 0 "${OPTIONS}waitfor gamemenu\nwait 4 polls\nkey up 2\nwaitfor cursor Menu system: Original\nkey enter 2\nwaitfor menu Language and interface\n"
run reel_title returning $OFF 1 "$T$REEL"
# The reel is still black this early, so nothing but the menu may show from here on.
run reel_game returning $OFF 1 "${T}key enter 2\nwaitfor play\nwait 20\nkey esc 2\n${T}key 225 20\nwait 3 polls\nkey 7 6\nwait 40 polls\nframedump $(engine_path "$tmp/reel_end")\nwait 20 polls\nkey esc 4\n${T}wait 20 polls\nframedump off\n"
run resolution returning $OFF 1 "${OPTIONS}waitfor menu Options\nkey down 2\nwaitfor cursor Display and graphics\nkey enter 2\nwaitfor menu Display and graphics\nkey right 2\nwait 10 polls\n"
TO_DISPLAY='waitfor menu Options\nkey down 2\nwaitfor cursor Display and graphics\nkey enter 2\nwaitfor menu Display and graphics\n'
run reel_resolution returning $OFF 1 "${T}key enter 2\nwaitfor play\nwait 20\nkey esc 2\n$T$REEL$TO_OPTIONS${TO_DISPLAY}wait 20 polls\nframedump $(engine_path "$tmp/resized")\nkey right 2\nwait 10 polls\nframedump off\n"
run over_game returning $OFF 1 "${T}key enter 2\nwaitfor play\nwait 20\nkey esc 2\n$T"
run play_options play $OFF 1 "wait 60\nkey 61 3\nwaitfor menu Options\n"
run picture returning 0 1 "$T"
run twinsun fresh 2 1 "$T"
run twinsun_again fresh 2 1 "$T"
wait
for n in "${RUNS[@]}"; do
    [ "$(cat "$tmp/$n.rc" 2>/dev/null)" = 0 ] || fail "$n: the run failed: $(tail -2 "$tmp/$n.err")"
    ! grep '^\[INFO\] menu: problem' "$tmp/$n/adeline.log" || fail "$n: the menu traced a problem"
    f=""
    for f in "$tmp/$n/frames"/*.png; do :; done
    [ -s "$f" ] || fail "$n: no frame"
    mv "$f" "$tmp/$n.png"
done
for n in reel_title reel_game reel_resolution; do
    grep -qx '\[INFO\] menu: reel' "$tmp/$n/adeline.log" || fail "$n: the reel did not play"
done
for n in resolution reel_resolution; do
    grep -q '^\[INFO\] menu: set resolution=' "$tmp/$n/adeline.log" || fail "$n: the resolution did not change"
done
[ -n "${KEEP_FRAMES:-}" ] && cp "$tmp"/*.png "$KEEP_FRAMES"
# The corner no row, title or picture comes to: how many colours it holds (black is one).
colours() { python3 "$REPO/scripts/dev/png_hash.py" "$tmp/$1.png" --count-colours 0,60,40,40; }
bad=""
for n in fresh returning page from_today reel_title reel_game resolution reel_resolution; do
    [ "$(colours $n)" = 1 ] || bad="$bad $n"
done
[ -z "$bad" ] || fail "with Background Off something is still behind the menu:$bad"
for n in over_game play_options picture; do
    [ "$(colours $n)" -gt 1 ] || bad="$bad $n"
done
[ -z "$bad" ] || fail "the scene, or the 1997 picture, is not behind the menu:$bad"
planet() { python3 "$REPO/scripts/dev/png_hash.py" "$tmp/$1.png" --count-colours 260,310,80,40; }
[ "$(planet twinsun)" -gt 8 ] || fail "Twinsun is not behind the title"
[ "$(planet fresh)" = 1 ] || fail "the planet's place is not black with Off: the check looks at the wrong place"
cmp -s "$tmp/twinsun.png" "$tmp/twinsun_again.png" || fail "Twinsun is not the same in two runs"
# all_black <dump> <what it is>: nothing behind the menu in any frame of it.
all_black() {
    local f shown=0 seen=0
    for f in "$tmp/$1"/*.png; do
        shown=$((shown + 1))
        [ "$(python3 "$REPO/scripts/dev/png_hash.py" "$f" --count-colours 0,60,40,40)" = 1 ] || seen=$((seen + 1))
    done
    [ "$shown" -ge 8 ] || fail "$2 showed $shown frames: the dump missed it"
    [ "$seen" = 0 ] || fail "$seen of $2's $shown frames show the picture or a scene with Background Off"
}
all_black start "start-up"
all_black reel_end "the end of the reel"
all_black resized "a resolution change after a game and the reel"
pass "the background is behind the title however it is come to (${#RUNS[@]} runs), and never over a scene"
