#!/usr/bin/env bash
# The new menu's pages as they are, kept so a change that should leave them alone can show it did
# (docs/plan/MENU_PLAN.md, before S2). On the software renderer only: every run prints the live
# renderer and must read software.
#
#   1. The hub and each page (Language and interface, Display and graphics, Sound, Controls and
#      camera, Advanced and reset, More options) is captured at 640x480 in English over black and
#      compared with its golden. The cursor row's plasma is left out of the compare, as in the
#      other ui goldens; its colours are counted instead. So is Advanced and reset's Console row,
#      which shows the build's version and commit and so differs on every build but one. More
#      options is captured twice, the second time further down. At 1280x720 and 1920x1080, with no
#      golden, the frame shown must be the frame drawn there too.
#   2. On each page, Right once on every row, Down to the next, and lba2.cfg is compared with a
#      run that only walked the page; then the same with Left, which reaches the volumes that
#      start at the top. The rows, the menu's set lines and the keys that changed
#      must match tests/savegame/corpus/baselines/menu/rows.txt. A capture shows a page, not what
#      its rows write.
#
# Fullscreen is there only where a window is possible, so it comes and goes by platform: the rows
# check leaves it out, and the Display and graphics golden is a desktop build's, which has it.
# A headless run has no audio, so Subtitles stays on whichever way it is stepped, and the Display
# page's Renderer row can start no GPU renderer and stays on Software. The goldens are GOG/Steam
# Classic data's (the Voices row lists the copy's voices).
# Menu system, the last row of Language and interface, is not stepped: it leaves for today's menu
# (test_menu_system_row.sh).
# Regenerate with: LBA2_UI_REGEN=1 bash tests/automation/test_menu_baseline.sh
# Tier: big
TESTNAME=menu_baseline
. "$(dirname "$0")/lib.sh"
precheck
software_renderer
export LC_ALL=C # the log holds the game font's CP850 too; every match here is by bytes

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
command -v python3 >/dev/null 2>&1 || skip "python3 needed to compare the captures (masked)"
UI="$REPO/tests/savegame/corpus/baselines/ui"
ROWS="$REPO/tests/savegame/corpus/baselines/menu/rows.txt"
LOG="$(user_dir)/adeline.log"
CFG="$(user_dir)/lba2.cfg"
OUT="$(mktemp_ext .txt)"
GOT="$(mktemp_ext .txt)"
WALKCFG="$(mktemp_ext .cfg)"
trap 'rm -f "$OUT" "$GOT" "$WALKCFG" "$SCRIPT"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# play <console commands> [walk]: the commands run once the save has settled, from a script of
# one per line behind a `wait 60`, since a walk round More options runs to thousands of characters
# and one --exec-at holds at most 1023. A walk is a second script, for a menu a command of the
# first opens: that command holds its own script until the menu closes, and the walk steps
# through the menu meanwhile, at its polls.
#
# The profile starts out naming the keys GOG's own lba2.cfg names and a row here steps: a key
# left to the install's config has no line in the profile until it changes, and a step is told by
# comparing two profiles.
SCRIPT="$(mktemp_ext .cfg)"
play() {
    local walk=()
    [ -n "${2:-}" ] && walk=(--exec "$2")
    { printf 'wait 60\n'; printf '%s' "renderer; devices pad none; devices mouse present; menutrace 1; menu_system 1; menu_background 0; menu_font 0; $1" | awk 'BEGIN { RS = "; *" } NF'; } >"$SCRIPT"
    rm -f "$LOG"
    printf '%s\n' 'Language: English' 'LanguageCD: English' 'WaveVolume: 127' 'MusicVolume: 127' \
        'MasterVolume: 127' 'CDVolume: 66' 'ReverseStereo: 0' 'AllCameras: 1' >"$CFG"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless --no-autosave --language English \
        --resolution "${SIZE:-640x480}" --vsync on ${NO_PACE[@]+"${NO_PACE[@]}"} --load "$(engine_path "$SAVE")" \
        --exec-file "$(engine_path "$SCRIPT")" ${walk[@]+"${walk[@]}"} --fixed-dt 16 --tick 200 --exit \
        >"$OUT" 2>&1 || fail "run '$1' returned non-zero: $(grep -m1 'never finished\|stopped short' "$OUT")"
    ! grep -m1 'could not schedule' "$OUT" || fail "a key was refused, so the run did not do what it says"
    is_software "$OUT" || fail "the run did not draw in software: $(grep -m1 'Renderer:' "$OUT")"
    ! grep '^\[INFO\] menu: problem' "$LOG" || fail "the menu traced a problem"
}

# Each page: its name, the cursor row's plasma at 640x480 (x,y,w,h), and the keys from the hub,
# which opens on Language and interface; each key waits for the menu to get where it leads.
HUB_PLASMA=46,91,549,49
# The Console row on Advanced and reset: "Console: <version> <commit>", centred.
VERSION_ROW=46,268,549,37
to() { printf 'key %s 2; waitfor cursor %s; ' "$1" "$2"; } # to <key> <row>
into() { printf 'key enter 2; waitfor menu %s' "$1"; }       # into <page>: Enter on its row
PAGES=(
    "Language and interface|46,91,549,49|$(into "Language and interface")"
    "Display and graphics|46,91,549,49|$(to down "Display and graphics")$(into "Display and graphics")"
    "Sound|46,91,549,49|$(to down "Display and graphics")$(to down Sound)$(into Sound)"
    "Controls and camera|46,91,549,49|$(to down "Display and graphics")$(to down Sound)$(to down "Controls and camera")$(into "Controls and camera")"
    "Advanced and reset|46,91,549,49|$(to up "Advanced and reset")$(into "Advanced and reset")"
    "More options|50,84,541,13|$(to up "Advanced and reset")$(into "Advanced and reset"); $(to down "Ask before overwriting")$(to down "More options")$(into "More options")"
)
page_name() { printf '%s' "${1%%|*}"; }
page_mask() { local r=${1#*|}; printf '%s' "${r%%|*}"; }
page_keys() { local r=${1#*|}; printf '%s' "${r#*|}"; }
# out <keys>: Esc once per page the keys opened, and once for the hub, until the game plays.
out() {
    local n i s=""
    n=$(printf '%s' "$1" | grep -o 'key enter' | wc -l)
    for i in $(seq 0 "$n"); do s="$s key esc 2; wait 30 polls;"; done
    printf '%s waitfor play' "$s"
}
slug() { printf '%s' "$1" | tr 'A-Z ' 'a-z_'; }
# The rows the cursor came to on the open page, in order, up to the first one named a second
# time; the page opens on its first row, which says no cursor line until it comes round.
walk() {
    awk -v page="$1" '!open { if ($0 == "[INFO] menu: open page=" page) open = 1; next }
        sub(/^\[INFO\] menu: cursor /, "") { if (seen[$0]++) exit; print }' "$LOG"
}
cfg_lines() { tr -d '\r' <"$1" | grep -v '^DisplayFullScreen:'; }

# 1. The hub and the pages, each against its golden.
capture() { # capture <name> <plasma> <keys> <golden>
    local name=$1 mask=$2 keys=$3 golden=$4 out colours a b
    out="$(mktemp_ext .png)"
    play "ui --black-bg menu-options $(engine_path "$out")" "waitfor menu Options${keys:+; }$keys"
    grep -q 'presented_matches_rendered=1' "$OUT" || { rm -f "$out"; fail "$name: the frame shown is not the frame drawn"; }
    [ -s "$out" ] || fail "no capture of $name"
    if [ "${LBA2_UI_REGEN:-}" = 1 ]; then
        mkdir -p "$(dirname "$golden")"
        cp "$out" "$golden"
    fi
    [ -f "$golden" ] || { rm -f "$out"; fail "golden not committed yet: $golden"; }
    colours=$(python3 "$REPO/scripts/dev/png_hash.py" "$out" --count-colours "$mask") || fail "could not read $name's plasma"
    [ "$colours" -ge 8 ] && [ "$colours" -le 64 ] \
        || fail "$name: the cursor row at $mask holds $colours colours, outside 8..64: not a drawn plasma (capture at $out)"
    local also=()
    [ "$name" = "Advanced and reset" ] && also=(--exclude "$VERSION_ROW")
    a=$(python3 "$REPO/scripts/dev/png_hash.py" "$out" --exclude "$mask" ${also[@]+"${also[@]}"})
    b=$(python3 "$REPO/scripts/dev/png_hash.py" "$golden" --exclude "$mask" ${also[@]+"${also[@]}"})
    [ "$a" = "$b" ] || fail "$name differs from $(basename "$golden") (capture at $out)"
    rm -f "$out"
}
capture hub "$HUB_PLASMA" "" "$UI/menu_new_hub.png"
for p in "${PAGES[@]}"; do
    name=$(page_name "$p")
    capture "$name" "$(page_mask "$p")" "$(page_keys "$p")" "$UI/menu_new_$(slug "$name").png"
done
# More options again, further down (scancode 78 is Page Down): groups with no experimental row,
# the mouse and the gamepad, and the head that carries the tag for all of its own, Graphics.
capture "More options, further down" 50,274,541,13 "$(page_keys "${PAGES[5]}"); key 78 2; \
waitfor cursor cam_ease_ms; key 78 2; waitfor cursor cam_stick_y; $(to down cam_stick_invert_x)\
$(to down cam_stick_invert)$(to down cam_stick_max_x)$(to down cam_stick_max_y)$(to down gfx_renderer)$(to down gpu_texfilter)$(to down quality)$(to down gpuscene)$(to down gfx_perspective)$(to down gfx_fov)wait 4 polls" "$UI/menu_new_more_options_tags.png"

for size in 1280x720 1920x1080; do
    out="$(mktemp_ext .png)"
    SIZE=$size play "ui menu-options $(engine_path "$out")" "waitfor menu Options; $(page_keys "${PAGES[1]}")"
    grep -q 'presented_matches_rendered=1' "$OUT" || { rm -f "$out"; fail "at $size the frame shown is not the frame drawn"; }
    [ -s "$out" ] || fail "no capture at $size"
    rm -f "$out"
done

# 2. What each page's rows write.
: >"$GOT"
for p in "${PAGES[@]}"; do
    name=$(page_name "$p")
    open="key 61 3; waitfor menu Options; $(page_keys "$p")"
    # The walk: Down until the page comes round, then out. Its lba2.cfg is the one to compare with.
    downs=""
    for _ in $(seq 1 70); do downs="$downs key down 2; wait 6 polls;"; done
    play "$open; $downs $(out "$(page_keys "$p")")"
    # The page opens on its first row, which the walk names last.
    rows=$(walk "$name" | awk '{ r[NR] = $0 } END { print r[NR]; for (i = 1; i < NR; i++) print r[i] }' | grep -vx Fullscreen | paste -sd, -)
    n=$(walk "$name" | wc -l)
    [ "$n" -gt 0 ] || fail "$name: the walk came to no row"
    [ -s "$CFG" ] || fail "$name: the walk wrote no lba2.cfg"
    cfg_lines "$CFG" >"$WALKCFG"
    printf '# %s\nrows %s\n' "$name" "$rows" >>"$GOT"
    # The steps: Right on each row, then Down, once round; then the same with Left, from a fresh
    # lba2.cfg. Left reaches what Right cannot: the volumes start at the top.
    for dir in right left; do
        steps=""
        for i in $(seq 1 "$n"); do
            [ "$name" = "Language and interface" ] && [ "$i" -eq "$n" ] || steps="$steps key $dir 2; wait 6 polls;"
            steps="$steps key down 2; wait 6 polls;"
        done
        play "$open; $steps $(out "$(page_keys "$p")")"
        {
            echo "## $dir"
            sed -E -n 's/^\[INFO\] menu: (set|refused) /\1 /p' "$LOG" | grep -v '^set fullscreen='
            cfg_lines "$CFG" | awk -F': ' 'NR == FNR { was[$1] = $2; next }
                { if (!($1 in was)) print "cfg " $1 ": (none) -> " $2; else if (was[$1] != $2) print "cfg " $1 ": " was[$1] " -> " $2; seen[$1] = 1 }
                END { for (k in was) if (!(k in seen)) print "cfg " k ": " was[k] " -> (none)" }' "$WALKCFG" - | sort
        } >>"$GOT"
    done
done
if [ "${LBA2_UI_REGEN:-}" = 1 ]; then
    mkdir -p "$(dirname "$ROWS")"
    cp "$GOT" "$ROWS"
fi
[ -f "$ROWS" ] || fail "baseline not committed yet: $ROWS"
diff -u "$ROWS" "$GOT" >&2 || fail "what the rows write differs from $(basename "$ROWS") (diff above)"

pass "the hub and ${#PAGES[@]} pages match their goldens, $(grep -c '^set ' "$ROWS") steps write what they wrote, in software"
