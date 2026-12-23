#!/usr/bin/env bash
# 2D UI over a GPU scene looks as it does on software (#883): the dialogue box, the options
# menu (the original and the new one, MenuSystem 1), the main menu Esc opens in play, the
# inventory, the cutscene bars, and a dialogue with the bars up, each captured from the window under OpenGL and SDL3 GPU
# and compared with software in the places the UI draws.
#
# Three checks, each against a software capture of the same run:
#   shade  a region's average colour is within TOL levels of software's on every channel:
#          a shaded box (it darkens the scene under it; a box the present cannot see
#          through comes out near-black instead), and the scene round the UI, which must
#          still show while the UI is up.
#   holes  where software draws pure black (text shadows, the cutscene bars), the GPU
#          frame is dark too: at
#          most HOLE_PCT percent of those pixels may be brighter than HOLE_LVL. Palette
#          index 0 in Log means "show the target" to the GPU present, so a black the UI
#          draws with index 0 shows the scene instead.
#   inks   the pixels of a surface drawn from a few palette colours (the plasma bar) are
#          colours software's capture of it uses, within HOLE_LVL/4 levels, all but INK_PCT
#          percent of them: a hole shows the scene's colours instead. The holes are a small
#          share of the bar (1.7% on main, against 2 pixels in 26256 once fixed). The
#          colours, not their places: the bar's plasma is at another point of its
#          animation under each renderer.
# The 3D itself differs between renderers, so no check compares scene pixels one by one.
# The plain scene, with no UI over it, runs through the same shade rectangles first: it
# must agree within TOL there, or the tolerance is not one the renderers can meet.
#
# Rectangles are in 640x480 window pixels, the resolution every run here uses.
# A machine where a renderer gets no device skips that renderer; LBA2_REQUIRE_GPU=1 makes
# that a failure instead. Needs Pillow.
# Tier: big
TESTNAME=gpu_ui_parity
. "$(dirname "$0")/lib.sh"
# No display needed: see test_headless_gpu.sh.
have_display() { return 0; }
precheck
python3 -c "from PIL import Image" 2>/dev/null || skip "Pillow not installed (pip install Pillow)"
# Outdoors (cube 42), so the scene is in the GPU's target behind every surface.
LBA2_TEST_SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$LBA2_TEST_SAVE" ] || skip "fixture save missing: $LBA2_TEST_SAVE"
# The renderer each run uses comes from its own lba2.cfg; this would override it.
unset LBA2_GPU_RENDERER

TOL=8 HOLE_LVL=40 HOLE_PCT=5 INK_PCT=0.25

WORK="$(mktemp -d "${TMPDIR:-/tmp}/lba2-gpuui-XXXXXX")"
trap 'rm -rf "$WORK"; _lib_cleanup' EXIT

# capture <tag> <Renderer cfg value> <verb...>: one run, its own user folder, a ui verb's
# capture (or the plain screenshot when the verb is "plain"). MENU_SYSTEM picks the menu.
# The rain is hidden: a drop starts again when it meets the depth buffer, drawing from the game's
# random numbers, and those also time the storm's lightning. With rain each renderer has its own
# flashes, and a capture taken in one shows the scene in the lightning's palette.
capture() {
    local tag=$1 renderer=$2 ud="$WORK/user-$1" png="$WORK/$1.png"
    shift 2
    mkdir -p "$ud"
    printf 'Renderer: %s\nMenuSystem: %s\n' "$renderer" "${MENU_SYSTEM:-0}" >"$ud/lba2.cfg"
    local what=(--exec-at 60 "ui $* $(engine_path "$png")")
    [ "$1" = plain ] && what=(--screenshot "$(engine_path "$png")")
    [ "$1" = cinema ] && what=(--exec-at 60 "cinema 1" --screenshot "$(engine_path "$png")")
    # The bars slide in over about 39 ticks; the dialogue opens once they are down.
    [ "$1" = cinema-dialog ] && what=(--exec-at 60 "cinema 1" --exec-at 160 "ui dialog 1 $(engine_path "$png")")
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless-gpu --no-autosave ${NO_PACE[@]+"${NO_PACE[@]}"} \
        --user-dir "$(engine_path "$ud")" --language English --resolution 640x480 --fixed-dt 16 \
        --load "$(engine_path "$LBA2_TEST_SAVE")" --exec "hide rain" "${what[@]}" --tick 400 \
        --exit >"$WORK/$tag.log" 2>&1 || fail "$tag: non-zero exit ($?)"
    [ -s "$png" ] || fail "$tag: no capture"
    if [ "$renderer" != 0 ]; then
        grep -q "saved what the window showed" "$WORK/$tag.log" \
            || fail "$tag: the capture is not the window's: $(grep -m1 -i 'window capture\|Screenshot saved' "$WORK/$tag.log")"
    fi
}

# compare <sw.png> <gpu.png> <check:x0,y0,x1,y1>...: prints one line per failed check.
compare() {
    python3 - "$TOL" "$HOLE_LVL" "$HOLE_PCT" "$INK_PCT" "$@" <<'PY'
import sys
from PIL import Image
tol, lvl, pct, inkpct = int(sys.argv[1]), int(sys.argv[2]), float(sys.argv[3]), float(sys.argv[4])
sw = Image.open(sys.argv[5]).convert("RGB").load()
gp = Image.open(sys.argv[6]).convert("RGB").load()
bad = 0
for spec in sys.argv[7:]:
    name, rect = spec.split(":")
    kind = name.split("/")[0]
    x0, y0, x1, y1 = (int(v) for v in rect.split(","))
    px = [(x, y) for y in range(y0, y1) for x in range(x0, x1)]
    if kind == "shade":
        ms = [sum(sw[p][c] for p in px) / len(px) for c in range(3)]
        mg = [sum(gp[p][c] for p in px) / len(px) for c in range(3)]
        if max(abs(a - b) for a, b in zip(ms, mg)) > tol:
            print("%s: average (%d,%d,%d), software (%d,%d,%d)" % ((name,) + tuple(mg) + tuple(ms)))
            bad += 1
    elif kind == "inks":
        inks = set(sw[p] for p in px)
        near = lvl // 4
        def known(c):
            return c in inks or any(max(abs(c[i] - k[i]) for i in range(3)) <= near for k in inks)
        cache = {}
        odd = 0
        for p in px:
            c = gp[p]
            if c not in cache:
                cache[c] = known(c)
            odd += not cache[c]
        if odd * 100.0 > inkpct * len(px):
            print("%s: %d of %d pixels are colours software's capture does not use here" % (name, odd, len(px)))
            bad += 1
    elif kind == "holes":
        black = [p for p in px if max(sw[p]) == 0]
        if not black:
            print("%s: software draws no black here; the rectangle has moved" % name)
            bad += 1
            continue
        lit = sum(1 for p in black if max(gp[p]) > lvl)
        if lit * 100.0 > pct * len(black):
            print("%s: %d of %d black pixels show something brighter" % (name, lit, len(black)))
            bad += 1
sys.exit(1 if bad else 0)
PY
}

# Where each surface draws, at 640x480 (rectangles inside the UI's frames, clear of text
# unless the check is for the text's shadow).
DIALOG=("shade/dialogue-box:20,430,620,465" "shade/dialogue-scene-above:0,0,640,330"
        "holes/dialogue-text-shadow:15,350,625,430")
MENU=("shade/menu-row-2:60,135,580,170" "shade/menu-row-3:60,190,580,225"
      "shade/menu-row-4:60,245,580,280" "shade/menu-scene-left:0,0,40,480"
      "shade/menu-scene-right:600,0,640,480" "inks/menu-plasma-bar:47,72,594,120")
NEWMENU=("shade/new-menu-row-2:60,160,580,185" "shade/new-menu-row-3:60,215,580,240"
         "shade/new-menu-help-box:20,350,620,420")
PAUSE=("shade/pause-row-2:60,205,580,240" "shade/pause-row-3:60,261,580,296"
       "shade/pause-scene-left:0,0,40,480" "shade/pause-scene-right:600,0,640,480"
       "inks/pause-plasma-bar:47,145,594,188")
INVENTORY=("shade/inventory-name-box:12,433,200,468" "holes/inventory-name-shadow:12,433,628,468")
CINEMA=("holes/cinema-bar-top:0,0,640,40" "holes/cinema-bar-bottom:0,440,640,480")
# The dialogue's copy of the scene must leave the bars black: the target has the scene there.
CINEMA_DIALOG=("${CINEMA[@]}" "shade/cinema-dialogue-box:20,400,620,430")
SCENE_ONLY=("${DIALOG[@]:0:2}" "${MENU[@]:0:5}" "${NEWMENU[@]}" "${PAUSE[@]:0:4}" "${INVENTORY[0]}")

timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless-gpu --no-autosave --user-dir "$(engine_path "$WORK/probe")" \
    --language English --tick 1 --exit >"$WORK/probe.log" 2>&1 \
    || skip "--headless-gpu does not run here: $(grep -m1 -iE 'headless-gpu|video|error' "$WORK/probe.log")"

capture sw-plain 0 plain
capture sw-dialog 0 dialog 1
capture sw-menu 0 menu-options
MENU_SYSTEM=1 capture sw-newmenu 0 menu-options
capture sw-pause 0 menu-pause
capture sw-inventory 0 inventory
capture sw-cinema 0 cinema
capture sw-cinema-dialog 0 cinema-dialog

checked="" failures=""
for pair in opengl:1 sdl3gpu:2; do
    name=${pair%%:*} r=${pair#*:}
    capture "$name-plain" "$r" plain
    if ! grep -q "renderer active: $name" "$WORK/$name-plain.log"; then
        [ "${LBA2_REQUIRE_GPU:-}" = 1 ] && fail "$name did not start under --headless-gpu"
        echo "note: $name did not start here, not checked"
        continue
    fi
    # The control: no UI, so these must agree, or TOL is wrong rather than the UI.
    out=$(compare "$WORK/sw-plain.png" "$WORK/$name-plain.png" "${SCENE_ONLY[@]}") \
        || fail "$name: the scene alone differs from software beyond $TOL levels, so the shade check cannot be trusted: $out"
    capture "$name-dialog" "$r" dialog 1
    capture "$name-menu" "$r" menu-options
    MENU_SYSTEM=1 capture "$name-newmenu" "$r" menu-options
    capture "$name-pause" "$r" menu-pause
    capture "$name-inventory" "$r" inventory
    capture "$name-cinema" "$r" cinema
    capture "$name-cinema-dialog" "$r" cinema-dialog
    for s in dialog menu newmenu pause inventory cinema cinema-dialog; do
        case $s in
            dialog) checks=("${DIALOG[@]}") ;;
            menu) checks=("${MENU[@]}") ;;
            newmenu) checks=("${NEWMENU[@]}") ;;
            pause) checks=("${PAUSE[@]}") ;;
            inventory) checks=("${INVENTORY[@]}") ;;
            cinema) checks=("${CINEMA[@]}") ;;
            cinema-dialog) checks=("${CINEMA_DIALOG[@]}") ;;
        esac
        out=$(compare "$WORK/sw-$s.png" "$WORK/$name-$s.png" "${checks[@]}") \
            || failures="$failures"$'\n'"$(printf '%s\n' "$out" | sed "s/^/  $name /")"
    done
    checked="$checked $name"
done
[ -n "$checked" ] || skip "neither GPU renderer starts here"
[ -z "$failures" ] || fail "2D UI over the GPU scene differs from software:$failures"

pass "the dialogue box, the menus, the inventory and the cutscene bars, alone and under a dialogue, look as on software under$checked"
