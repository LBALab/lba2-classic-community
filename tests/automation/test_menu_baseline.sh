#!/usr/bin/env bash
# The new menu's pages as they are, kept so a change that should leave them alone can show it did
# (docs/plan/MENU_PLAN.md, before S2). On the software renderer only: every run prints the live
# renderer and must read software.
#
#   1. The hub and each page (Language and interface, Display and graphics, Sound, Controls and
#      camera, Advanced and reset, More options) is captured at 640x480 in English over black and
#      compared with its golden. The cursor row's plasma is left out of the compare, as in the
#      other ui goldens; its colours are counted instead. So is Advanced and reset's Console row,
#      which shows the build's version and commit and so differs on every build but one.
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
trap 'rm -f "$OUT" "$GOT" "$WALKCFG"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# play <ticks> <console commands>: the commands run once the save has settled, split over as many
# --exec-at as they need (each holds at most 1023 characters; a walk round More options is more).
play() {
    local chunks=() line
    while IFS= read -r line; do chunks+=(--exec-at 60 "$line"); done < <(printf '%s' "renderer; menutrace 1; menu_system 1; $2" |
        awk 'BEGIN { RS = "; *" } NF { if (length(cur) + length($0) > 900) { print cur; cur = "" } cur = cur (cur == "" ? "" : "; ") $0 } END { if (cur != "") print cur }')
    rm -f "$LOG" "$CFG"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless --no-autosave --language English \
        --resolution 640x480 --vsync on ${NO_PACE[@]+"${NO_PACE[@]}"} --load "$(engine_path "$SAVE")" \
        "${chunks[@]}" --fixed-dt 16 --tick "$1" --exit >"$OUT" 2>&1 \
        || fail "run '$2' returned non-zero"
    ! grep -m1 'could not schedule' "$OUT" || fail "a key was refused, so the run did not do what it says"
    is_software "$OUT" || fail "the run did not draw in software: $(grep -m1 'Renderer:' "$OUT")"
    ! grep '^\[INFO\] menu: problem' "$LOG" || fail "the menu traced a problem"
}

# Each page: its name, the cursor row's plasma at 640x480 (x,y,w,h), and the keys from the hub,
# which opens on Language and interface.
HUB_PLASMA=46,91,549,49
# The Console row on Advanced and reset: "Console: <version> <commit>", centred.
VERSION_ROW=46,240,549,37
PAGES=(
    "Language and interface|46,119,549,49|key enter 2 0"
    "Display and graphics|46,91,549,49|key down 2 0; key enter 2 4"
    "Sound|46,91,549,49|key down 2 0; key down 2 4; key enter 2 8"
    "Controls and camera|46,91,549,49|key down 2 0; key down 2 4; key down 2 8; key enter 2 12"
    "Advanced and reset|46,119,549,49|key up 2 0; key enter 2 4"
    "More options|50,84,541,13|key up 2 0; key enter 2 4; key down 2 10; key enter 2 14"
)
page_name() { printf '%s' "${1%%|*}"; }
page_mask() { local r=${1#*|}; printf '%s' "${r%%|*}"; }
page_keys() { local r=${1#*|}; printf '%s' "${r#*|}"; }
# keys_at <frame> <keys>: the keys moved to start at <frame>.
keys_at() { printf '%s' "$2" | awk -v at="$1" -F'; ' '{for (i = 1; i <= NF; i++) {n = split($i, w, " "); w[n] += at; s = w[1]; for (j = 2; j <= n; j++) s = s " " w[j]; printf "%s%s", (i > 1 ? "; " : ""), s}}'; }
# out_at <frame> <keys>: Esc once per page the keys opened, and once for the hub, 30 polls apart.
out_at() {
    local n i s=""
    n=$(printf '%s' "$2" | grep -o 'key enter' | wc -l)
    for i in $(seq 0 "$n"); do s="$s key esc 2 $(($1 + 30 * i));"; done
    printf '%s' "$s"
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
    play 200 "$keys${keys:+; }ui --black-bg menu-options $(engine_path "$out")"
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
    a=$(python3 "$REPO/scripts/dev/png_hash.py" "$out" --exclude "$mask" "${also[@]}")
    b=$(python3 "$REPO/scripts/dev/png_hash.py" "$golden" --exclude "$mask" "${also[@]}")
    [ "$a" = "$b" ] || fail "$name differs from $(basename "$golden") (capture at $out)"
    rm -f "$out"
}
capture hub "$HUB_PLASMA" "" "$UI/menu_new_hub.png"
for p in "${PAGES[@]}"; do
    name=$(page_name "$p")
    capture "$name" "$(page_mask "$p")" "$(keys_at 6 "$(page_keys "$p")")" "$UI/menu_new_$(slug "$name").png"
done

# 2. What each page's rows write.
: >"$GOT"
for p in "${PAGES[@]}"; do
    name=$(page_name "$p")
    open="key 61 3; $(keys_at 20 "$(page_keys "$p")")"
    # The walk: Down until the page comes round, then out. Its lba2.cfg is the one to compare with.
    downs="" f=50
    for _ in $(seq 1 70); do downs="$downs key down 2 $f;" f=$((f + 6)); done
    play $((f + 200)) "$open; $downs $(out_at $((f + 20)) "$(page_keys "$p")")"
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
        steps="" f=50
        for _ in $(seq 1 "$n"); do steps="$steps key $dir 2 $f; key down 2 $((f + 6));" f=$((f + 12)); done
        play $((f + 200)) "$open; $steps $(out_at $((f + 20)) "$(page_keys "$p")")"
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
