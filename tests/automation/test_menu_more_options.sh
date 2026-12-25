#!/usr/bin/env bash
# More options, the new menu's first page (SOURCES/OPTIONS/, docs/plan/MENU_PLAN.md M1), walked
# by its keys from play. `menu_system 1` makes Options open the new menu's hub, so F4 opens it
# and Up, Enter, Down, Enter reach More options through Advanced and reset.
#
#   1. Down held walks every row once and wraps to the first: each listed setting is a row,
#      none twice, the switches other pages hold are not listed, menu_system among them, and
#      Fix retail bugs leads its fixes. On each group's own row the voice says that group's help, in English and
#      in French.
#   2. Right twice and Left once on the first row step it 60, 65, 70, 65, and lba2.cfg holds
#      the 65 written through Settings_Apply.
#   3. Up wraps to the last row, Fix retail exploits; Right turns it to No, and Fix retail bugs
#      stays on Yes. The row above it is a retail fix; Right turns it off, and the master moves
#      to Custom (RetailFix_FixChanged), as the console does.
#   4. The page opens and is captured whole in the six Text languages at 1920x1080, and in
#      English at 640x480.
#   5. With today's menu (menu_system 0, the default), Options > Advanced options > More
#      options opens the page; Esc goes back to Advanced options, and Enter opens it again.
#   6. The game's Menus input (F10 on the keyboard, Start on a pad) goes back a page, as it
#      does on today's menu, and leaves the menu from its hub.
#   7. A key held from play through the opening neither presses nor repeats.
#   8. Right on the Graphics group's renderer row switches the live renderer. A renderer that
#      cannot start (headless has no window for OpenGL, and usually no GPU device) is stepped
#      past, so the row ends on the renderer that runs, and lba2.cfg's Renderer says it.
#   9. A boot from Renderer: 1 that falls back to software: the row and gfx_renderer say
#      Software, and lba2.cfg keeps the 1 unless the run sets the row, to Software included.
#  10. Where OpenGL starts under --headless-gpu: Right picks it and lba2.cfg says it, and a boot
#      LBA2_GPU_RENDERER put on it reads so on the row, over a Renderer: 0 that stays.
#
# No run may trace a "problem" line: a console name in More options' own lists that names no
# setting, a row left out because the page is full, or a row's help cut short of its end (the
# walk comes to every row).
#
# Console `menutrace 1` has the menu write "[INFO] menu: ..." trace lines to adeline.log; the
# checks read those.
# Tier: medium
TESTNAME=menu_more_options
. "$(dirname "$0")/lib.sh"
precheck
software_renderer

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
LOG="$(user_dir)/adeline.log"
CFG="$(user_dir)/lba2.cfg"
cfg_has() { tr -d '\r' <"$CFG" | grep -qx "$1"; } # lba2.cfg is written with CRLF line ends
OUT="$(mktemp_ext .txt)"
SCRIPT="$(mktemp_ext .cfg)"
trap 'rm -f "$OUT" "$SCRIPT"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# RENDERER is what lba2.cfg's Renderer says before the run (none: no lba2.cfg), and MODE the run's
# mode in place of --headless.
# play <resolution> <language> <console commands> [walk]: the commands run once the save has
# settled, from a script of one per line behind a `wait 60`: a walk to a row far down the page
# is longer than the 1023 characters one --exec-at holds. A walk is a script of its own, for a menu one of the commands opens (`ui`): that
# command holds the commands' script until the menu closes, and the walk steps through it.
play() {
    local walkargs=()
    [ -n "${4:-}" ] && walkargs=(--exec "$4")
    { printf 'wait 60\n'; printf '%s' "menutrace 1; ${MENU_SYSTEM-menu_system 1; }$3" | awk 'BEGIN { RS = "; *" } NF'; } >"$SCRIPT"
    rm -f "$LOG" "$CFG"
    [ -z "${RENDERER:-}" ] || printf 'Renderer: %s\n' "$RENDERER" >"$CFG"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" "${MODE:---headless}" --no-autosave --language "$2" \
        --resolution "$1" --vsync on ${NO_PACE[@]+"${NO_PACE[@]}"} --load "$(engine_path "$SAVE")" \
        --exec-file "$(engine_path "$SCRIPT")" ${walkargs[@]+"${walkargs[@]}"} --fixed-dt 16 --tick "${TICKS:-300}" --exit >"$OUT" 2>&1 \
        || fail "run '$3' at $1 in $2 returned non-zero"
    ! grep -q -- '--language: invalid' "$OUT" || fail "--language $2 was refused, so the run was in English"
    ! grep '^\[INFO\] menu: problem' "$LOG" || fail "More options traced a problem"
}
# Each key waits for the menu to get where it leads: to <key> <row>; into <page>; step <key>, on
# More options' row. The rows of today's menu are named as it shows them, More options' by their
# console names.
to() { printf 'key %s 2; waitfor cursor %s; ' "$1" "$2"; }
into() { printf 'key enter 2; waitfor menu %s; ' "$1"; }
step() { printf 'key %s 2; waitfor menu More options; ' "$1"; }
# The way to More options once the menu is open: the hub opens on its first row, Up comes round
# to Advanced and reset, its last, Enter opens it on Fix retail bugs, and Down and Enter open its
# More options row.
TO_MORE="waitfor menu Options; $(to up "Advanced and reset")$(into "Advanced and reset")$(to down "Ask before overwriting")$(to down "More options")\
$(into "More options")"
# Esc back a page to <page>, or out to play.
back() { printf 'key esc 2; waitfor menu %s; ' "$1"; }
OUT_TO_PLAY="key esc 2; waitfor play"
# run <resolution> <language> <keys>: F4 opens the menu from play and its keys reach More options,
# the keys walk it, and Esc goes back to Advanced and reset, the hub, and out.
run() {
    play "$1" "$2" "key 61 3; $TO_MORE$3$(back "Advanced and reset")$(back Options)$OUT_TO_PLAY"
    grep -q '\[INFO\] menu: close options' "$LOG" || fail "the menu did not close after '$3'"
}
# More options' rows are console names; the hub's and Advanced and reset's are words.
cursor_rows() { sed -n 's/^\[INFO\] menu: cursor \([a-z_][a-z_0-9]*\)$/\1/p' "$LOG"; }

# 1. The walk. The cursor starts on the first row, so the trace names it when Down wraps to it,
# and the walk is every row up to the first one named a second time.
run 640x480 English "key down 400; waitfor menu More options; "
rows=$(cursor_rows)
walk=$(printf '%s\n' "$rows" | awk 'seen[$0]++ {exit} {print}')
n=$(printf '%s\n' "$walk" | wc -l | tr -d ' ')
[ "$n" -lt "$(printf '%s\n' "$rows" | wc -l | tr -d ' ')" ] || fail "Down never came round to a row again"
first=$(printf '%s\n' "$walk" | tail -n 1)
[ "$n" -ge 40 ] || fail "only $n rows: a settings table's rows are missing"
for s in cam_follow cam_interior snd_master gfx_texfilter menu_system; do
    printf '%s\n' "$walk" | grep -qx "$s" && fail "$s is listed, but another page holds it"
done
after=$(printf '%s\n' "$walk" | grep -A1 -x fix_retail | tail -n 1)
case "$after" in fix_*) ;; *) fail "Fix retail bugs is not followed by its fixes (next: '$after')" ;; esac

# The voice on each group's own row, the console name its kGroups entry names, is that group's
# help in the run's Text language (MENU_HELP.TSV's column for it). It once kept the first
# group's help all the way down (2026-11-11, in the menu prototype). The trace logs the voice
# in CP850, as the game font draws it.
groups=$(tr '\n' ' ' <"$REPO/SOURCES/OPTIONS/OPTIONS_SETTINGS.CPP" \
    | grep -o '{"[a-z_0-9]*", *{LABEL([A-Z_0-9]*), *HELP([A-Z_0-9]*)' \
    | sed 's/{"\([a-z_0-9]*\)".*HELP(\([A-Z_0-9]*\))/\1 \2/')
[ -n "$groups" ] || fail "no group found in OPTIONS_SETTINGS.CPP's kGroups"
voice_check() { # voice_check <language> <MENU_HELP.TSV column>
    local said cvar id want got
    said=$(LC_ALL=C awk '/^\[INFO\] menu: cursor /{if (row != "") print row "\t" voice; row = $4; next}
        /^\[INFO\] menu: say /{voice = substr($0, 18)} END {if (row != "") print row "\t" voice}' "$LOG")
    while read -r cvar id; do
        want=$(LC_ALL=C awk -F'\t' -v id="$id" -v c="$2" '$1 == id {print $c}' "$REPO/SOURCES/MENU_HELP.TSV" \
            | iconv -f UTF-8 -t CP850)
        got=$(printf '%s\n' "$said" | LC_ALL=C awk -F'\t' -v r="$cvar" '$1 == r {print $2; exit}')
        [ -n "$want" ] || fail "MENU_HELP.TSV has no $1 text for $id"
        [ "$got" = "$want" ] || fail "in $1 on $cvar the voice says '$got', not $id"
    done <<<"$groups"
}
voice_check English 2
run 640x480 FR "key down 400; waitfor menu More options; "
voice_check French 3

# 2. Left and Right step the first row and write lba2.cfg.
run 640x480 English "$(step right)$(step right)$(step left)"
sets=$(sed -n "s/^\[INFO\] menu: set $first=//p" "$LOG" | tr '\n' ' ')
[ "$sets" = "65 70 65 " ] || fail "$first stepped '$sets', want '65 70 65'"
cfg_has 'FollowCamReengageFrames: 65' || fail "lba2.cfg does not hold the 65 set"

# 3. Fix retail exploits, the last group's one row, changes alone. A retail fix changed from the
# page moves its master to Custom.
run 640x480 English "$(step up)$(step right)"
last=$(cursor_rows | tail -n 1)
[ "$last" = fix_exploits ] || fail "the last row is '$last', not fix_exploits"
grep -q "^\[INFO\] menu: set fix_exploits=No" "$LOG" || fail "Right did not turn fix_exploits to No"
cfg_has 'ExploitFixes: 0' || fail "lba2.cfg does not hold fix_exploits' No"
cfg_has 'RetailFixes: 1' || fail "the master moved when fix_exploits changed"
run 640x480 English "$(step up)$(step up)$(step right)"
last=$(cursor_rows | tail -n 1)
case "$last" in fix_*) ;; *) fail "the row above fix_exploits is '$last', not a retail fix" ;; esac
grep -q "^\[INFO\] menu: set $last=Off" "$LOG" || fail "Right did not turn $last off"
cfg_has 'RetailFixes: 2' || fail "the master is not Custom after a fix changed"

# 4. Every Text language at the top of the resolution list, English at its foot, captured as
# presented.
# The short codes: --language takes "Français" with its cedilla, not "Francais".
for spot in 640x480:EN 1920x1080:EN 1920x1080:FR 1920x1080:DE 1920x1080:SP 1920x1080:IT 1920x1080:PO; do
    res=${spot%%:*} lang=${spot#*:}
    out="$(mktemp_ext .png)"
    play "$res" "$lang" "ui menu-options $(engine_path "$out")" "$TO_MORE"
    grep -q '\[INFO\] menu: open page=More options' "$LOG" || fail "More options did not open at $res in $lang"
    grep -q 'presented_matches_rendered=1' "$OUT" \
        || { rm -f "$out"; fail "More options at $res in $lang: the frame shown is not the frame drawn"; }
    [ -s "$out" ] || fail "no capture at $res in $lang"
    rm -f "$out"
done

# 5. Today's menu: Options' Advanced options is two rows up from its first, More options one
# row up from Advanced options' first. Each opening is a menu loop of its own (init), closed
# by Esc back to Advanced options; then Esc twice leaves Advanced options and Options.
MENU_SYSTEM='' TICKS=600 play 640x480 English "key 61 3; waitfor cursor Return to the game; $(to up "Menu system: Original")\
$(to up Controls)$(to up "Advanced options")$(to enter "Return to previous menu")$(to up "More options")$(into "More options")\
$(to esc "More options")$(into "More options")$(to esc "More options")$(to esc "Advanced options")$OUT_TO_PLAY"
opens=$(grep -c '^\[INFO\] menu: open page=More options' "$LOG")
closes=$(grep -c '^\[INFO\] menu: close menu' "$LOG")
[ "$opens" = 2 ] && [ "$closes" = 2 ] || fail "today's menu opened More options $opens times and closed it $closes times, want 2 and 2"

# 6. F10 is scancode 67 (F4 is 61). It goes back a page, as Esc does, and as it does on today's
# menu: three presses leave More options, Advanced and reset and the hub.
play 640x480 English "key 61 3; ${TO_MORE}key 67 2; waitfor menu Advanced and reset; key 67 2; waitfor menu Options; \
key 67 2; waitfor play"
grep -q '\[INFO\] menu: open page=More options' "$LOG" || fail "More options did not open before F10"
grep -q '\[INFO\] menu: close options' "$LOG" || fail "three F10 presses did not close the menu"

# 7. Up held from play through F4 neither presses nor repeats; once let go, a press moves one row
# (on the hub, from its first row round to Advanced and reset).
play 640x480 English "key up 150; key 61 3 20; waitfor menu Options; $(to up "Advanced and reset")$OUT_TO_PLAY"
moves=$(grep -c '^\[INFO\] menu: cursor ' "$LOG")
[ "$moves" = 1 ] || fail "Up held through the opening moved the cursor $moves times, want 1 (the press after it)"

# 8. The renderer row, reached from the first row by the shorter way round: Down to it, or Up
# past the last row (the walk lists rows 2 to n, then row 1).
at=$(printf '%s\n' "$walk" | grep -n -x gfx_renderer | cut -d: -f1)
[ -n "$at" ] || fail "the renderer row gfx_renderer is not in More options"
if [ "$at" -le $((n - at)) ]; then way=down presses=$at; else way=up presses=$((n - at)); fi
keys=""
for _ in $(seq "$presses"); do keys="$keys$(step "$way")"; done
run 640x480 English "$keys$(step right)"
[ "$(cursor_rows | tail -n 1)" = gfx_renderer ] || fail "$presses $way presses did not reach gfx_renderer"
steps=$(sed -E -n 's/^\[INFO\] menu: (set|refused) gfx_renderer=/\1 /p' "$LOG" | paste -sd, -)
[ -n "$steps" ] || fail "Right on gfx_renderer set nothing"
# Each refused renderer is one the row did not keep: the set before it already reads another.
sed -E -n 's/^\[INFO\] menu: (set|refused) gfx_renderer=/\1 /p' "$LOG" | awk '
    $1 == "set" { shown = $2 }
    $1 == "refused" && $2 == shown { bad = 1 }
    END { exit bad }' || fail "the row shows a renderer it was refused: $steps"
last=$(sed -n 's/^\[INFO\] menu: set gfx_renderer=//p' "$LOG" | tail -n 1)
case "$last" in Software) want=0 ;; OpenGL/ES) want=1 ;; "SDL3 GPU") want=2 ;; *) fail "gfx_renderer ended on '$last'" ;; esac
cfg_has "Renderer: $want" || fail "the row ended on $last, but lba2.cfg's Renderer is not $want"
# Back on Software, where it started, only once both GPU renderers were tried and refused.
if [ "$last" = Software ]; then
    for r in OpenGL/ES "SDL3 GPU"; do
        grep -qx "\[INFO\] menu: refused gfx_renderer=$r" "$LOG" || fail "the row came back to Software without trying $r: $steps"
    done
fi

# 9. Headless has no window for OpenGL, so a boot from Renderer: 1 draws in software. Left
# alone, the row reads that and lba2.cfg keeps the 1 for the next start.
reads() { # reads <value> <what for>: the run's `get gfx_renderer` printed it
    local got
    got=$(sed -n 's/^\[control\] gfx_renderer = //p' "$OUT" | tr -d '\r' | tail -n 1)
    [ "$got" = "$1" ] || fail "gfx_renderer reads '$got' $2, want $1"
}
READ="renderer; get gfx_renderer; "
RENDERER=1 run 640x480 English "$READ$keys"
is_software "$OUT" || fail "the boot from Renderer: 1 did not fall back: $(grep -m1 'Renderer:' "$OUT")"
reads 0 "after a boot that fell back to software"
cfg_has 'Renderer: 1' || fail "a run that never touched the renderer changed lba2.cfg's Renderer from 1"
# Right goes on from Software, so OpenGL/ES is the first it tries. What the row ends on is saved.
RENDERER=1 run 640x480 English "$keys$(step right)"
tried=$(sed -n 's/^\[INFO\] menu: refused gfx_renderer=//p' "$LOG" | head -n 1)
[ "$tried" = OpenGL/ES ] || fail "after a boot that fell back, Right tried '$tried' first, not OpenGL/ES: the row did not show Software"
[ "$(sed -n 's/^\[INFO\] menu: set gfx_renderer=//p' "$LOG" | tail -n 1)" = "$last" ] || fail "Right after a fallback did not end on $last"
cfg_has "Renderer: $want" || fail "$last set on the row after a fallback was not saved"
# Software set in the console is a choice too: by the command, and by the cvar, also where a
# runonly set the same just before.
RENDERER=1 play 640x480 English "renderer software"
cfg_has 'Renderer: 0' || fail "'renderer software' after a fallback was not kept"
RENDERER=1 play 640x480 English "runonly gfx_renderer 0; gfx_renderer 0"
cfg_has 'Renderer: 0' || fail "gfx_renderer 0 after a runonly of it was not kept"

# 10. The same row where OpenGL has a window to draw in.
gpu=""
if timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless-gpu --no-autosave --tick 1 --exit >"$OUT" 2>&1; then
    MODE=--headless-gpu RENDERER=0 run 640x480 English "$keys$(step right)$READ"
    if grep -q 'renderer active: opengl' "$OUT"; then
        reads 1 "after Right picked OpenGL/ES"
        cfg_has 'Renderer: 1' || fail "OpenGL/ES picked on the row was not saved"
        LBA2_GPU_RENDERER=opengl MODE=--headless-gpu RENDERER=0 run 640x480 English "$READ$keys"
        grep -q '^\[control\] Renderer: opengl' "$OUT" || fail "LBA2_GPU_RENDERER=opengl did not start OpenGL"
        reads 1 "while LBA2_GPU_RENDERER has OpenGL draw"
        cfg_has 'Renderer: 0' || fail "LBA2_GPU_RENDERER changed lba2.cfg's Renderer from 0"
        gpu=", OpenGL picked and put on for one run"
    fi
fi
[ -n "$gpu" ] || echo "note: OpenGL did not start here under --headless-gpu, 10 not checked"

pass "$n rows walked, the group help said in English and French, steps written, a fix moves the master to Custom, 7 captures, opened twice from today's menu, F10 leaves, a held key waits, the renderer row ends on a renderer that runs ($steps), a fallback at boot shows and is not saved$gpu"
