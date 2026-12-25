#!/usr/bin/env bash
# The new menu's Language and interface page (SOURCES/OPTIONS/, docs/plan/MENU_PLAN.md M2), walked
# by its keys from play. `menu_system 1` makes Options open the hub, which opens on this page's row.
#
#   1. Enter opens the page; Text, Voices, Subtitles, Font, Background and Menu system come round, each saying its help
#      (MENU_HELP.TSV). With no voices in the copy there is no Voices row.
#   2. Voices offers the languages this copy has voices for, as the log's "Voices in this copy"
#      names them, then None, and comes round. Left on English is None, and lba2.cfg keeps
#      LanguageCD: None. Subtitles stays on with no voices, as today's Display text row does.
#   3. Right on Text is Français: the menu speaks French at once, and lba2.cfg keeps
#      Language: Français.
#   4. The page is captured whole in the six Text languages at 1920x1080 and in English at
#      640x480, the frame shown the frame drawn.
#
# The copy's voices decide what step 2 expects, so the run is the same on GOG data (English,
# French, German) and on the US CD (English alone). No run may trace a "problem" line.
# Tier: medium
TESTNAME=menu_language
. "$(dirname "$0")/lib.sh"
precheck
export LC_ALL=C # the log holds the game font's CP850 too; every match here is by bytes

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
LOG="$(user_dir)/adeline.log"
CFG="$(user_dir)/lba2.cfg"
cfg_has() { tr -d '\r' <"$CFG" | grep -qx "$1"; } # lba2.cfg is written with CRLF line ends
OUT="$(mktemp_ext .txt)"
trap 'rm -f "$OUT"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# play <resolution> <language or ""> <console commands> [walk]: the commands run once the save
# has settled. With no language the cfg's is used, so lba2.cfg keeps what the menu chose. A walk
# is a script of its own, for a menu one of the commands opens (`ui`): that command holds the
# commands' script until the menu closes, and the walk steps through it. OWN is what the profile's
# lba2.cfg says before the run: a key it leaves to the install's own config gets no line there
# until it changes, so a run that ends on the value it began with names the key first.
OWN=""
play() {
    local walkargs=()
    [ -n "${4:-}" ] && walkargs=(--exec "$4")
    rm -f "$LOG" "$CFG"
    [ -z "$OWN" ] || printf '%s\n' "$OWN" >"$CFG"
    local langarg=()
    [ -n "$2" ] && langarg=(--language "$2")
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless --no-autosave ${langarg[@]+"${langarg[@]}"} \
        --resolution "$1" --vsync on ${NO_PACE[@]+"${NO_PACE[@]}"} --load "$(engine_path "$SAVE")" \
        --exec-at 60 "menutrace 1; menu_system 1; $3" ${walkargs[@]+"${walkargs[@]}"} --fixed-dt 16 --tick 300 --exit >"$OUT" 2>&1 \
        || fail "run '$3' at $1 in ${2:-the cfg language} returned non-zero"
    ! grep -q -- '--language: invalid' "$OUT" || fail "--language $2 was refused"
    ! grep '^\[INFO\] menu: problem' "$LOG" || fail "the menu traced a problem"
    grep -q '\[INFO\] menu: open page=Language and interface' "$LOG" \
        || fail "Enter on the hub did not open Language and interface at $1"
}
PAGE="Language and interface"
# Each key waits for the menu to get where it leads: to <key> <row>; step <key>, on the row.
to() { printf 'key %s 2; waitfor cursor %s; ' "$1" "$2"; }
step() { printf 'key %s 2; waitfor menu %s; ' "$1" "$PAGE"; }
HUB="waitfor menu Options; key enter 2; waitfor menu $PAGE" # the hub opens on this page's row
OPEN="key 61 3; $HUB"                                      # from play
BACK="key esc 2; waitfor menu Options; key esc 2; waitfor play" # out to the hub, then play
# The rows the cursor came to on the page, in order, up to the first one named a second time.
walk() {
    awk -v page="$PAGE" '!open { if ($0 == "[INFO] menu: open page=" page) open = 1; next }
        sub(/^\[INFO\] menu: cursor /, "") { if (seen[$0]++) exit; print }' "$LOG"
}
said() {
    awk '/^\[INFO\] menu: cursor /{row = substr($0, 21); next}
        /^\[INFO\] menu: say / && row != "" {print row "\t" substr($0, 18); row = ""}' "$LOG"
}
help_en() { awk -F'\t' -v id="$1" '$1 == id {print $2}' "$REPO/SOURCES/MENU_HELP.TSV"; }
says() { # says <row> <MENU_HELP id>
    local got want
    got=$(said | awk -F'\t' -v r="$1" '$1 == r {print $2; exit}')
    want=$(help_en "$2")
    [ -n "$want" ] || fail "MENU_HELP.TSV has no $2"
    case "$got" in "$want" | "$want @P"*) ;; *) fail "on $1 the voice says '$got', not $2 ('$want')" ;; esac
}
sets() { sed -n 's/^\[INFO\] menu: set //p' "$LOG" | paste -sd, -; }

# 1. The page's rows, Down held until it comes round.
play 640x480 English "$OPEN; key down 60; waitfor menu $PAGE; $BACK"
voices=$(sed -n 's/^\[INFO\] Voices in this copy: *//p' "$LOG" | head -1 | sed 's/ *$//')
[ -n "$voices" ] || fail "the log does not say which voices the copy has"
rows=$(walk | paste -sd, -)
if [ "$voices" = none ]; then want="Subtitles,Font,Background,Menu system,Text"; else want="Voices,Subtitles,Font,Background,Menu system,Text"; fi
[ "$rows" = "$want" ] || fail "the page's rows came '$rows', want '$want' (voices: $voices)"
says Text MENU_HELP_TEXT_LANG
says Subtitles MENU_HELP_SUBTITLES
says Font MENU_HELP_FONT
says Background MENU_HELP_BACKGROUND
says "Menu system" MENU_HELP_MENU_SYSTEM
[ "$voices" = none ] || says Voices MENU_HELP_VOICE_LANG

# 2. Voices, Right once per choice: the languages present, None, and round to the first.
if [ "$voices" != none ]; then
    names=() # trace names, in the order the row offers them
    for v in $voices; do
        case $v in EN) names+=(English) ;; FR) names+=("Français") ;; DE) names+=(Deutsch) ;; esac
    done
    keys=""
    for _ in "${names[@]}" None; do keys="$keys$(step right)"; done
    OWN="LanguageCD: ${names[0]}"
    play 640x480 "" "$OPEN; $(to down Voices)$keys$BACK"
    want=""
    for n in "${names[@]:1}" None "${names[0]}"; do want="${want:+$want,}voice_lang=$n"; done
    [ "$(sets)" = "$want" ] || fail "Right on Voices set '$(sets)', want '$want'"
    cfg_has "LanguageCD: ${names[0]}" || fail "lba2.cfg does not hold LanguageCD: ${names[0]} after coming round"

    # Left on the first language is None; Subtitles, Enter on it, stays on with no voices.
    OWN="FlagDisplayText: ON"
    play 640x480 "" "$OPEN; $(to down Voices)$(step left)$(to down Subtitles)$(step enter)$BACK"
    OWN=""
    [ "$(sets)" = "voice_lang=None" ] || fail "Left on Voices then Enter on Subtitles set '$(sets)', want 'voice_lang=None' alone"
    cfg_has "LanguageCD: None" || fail "lba2.cfg does not hold LanguageCD: None"
    cfg_has "FlagDisplayText: ON" || fail "Subtitles went off with no voices to hear"
fi

# 3. Text: Right is Français, the voice speaks French on the next row, lba2.cfg keeps it.
play 640x480 "" "$OPEN; $(step right)key down 2; waitfor menu $PAGE; $BACK"
[ "$(sets)" = "text_lang=Français" ] || fail "Right on Text set '$(sets)', want 'text_lang=Français'"
help_fr=$(awk -F'\t' '$1 == "MENU_HELP_SUBTITLES" || ($1 == "MENU_HELP_VOICE_LANG" && v != "none") {print $3; exit}' \
    v="$voices" "$REPO/SOURCES/MENU_HELP.TSV")
grep -qF "menu: say $help_fr" "$LOG" || fail "after Text went to Français the voice did not say '$help_fr'"
tr -d '\r' <"$CFG" | iconv -f CP850 -t UTF-8 2>/dev/null | grep -qx 'Language: Français' \
    || tr -d '\r' <"$CFG" | grep -qx 'Language: Français' \
    || fail "lba2.cfg does not hold Language: Français"

# 4. The page reached from the hub before the capture is taken, in every Text language.
captures=0
for spot in 640x480:EN 1920x1080:EN 1920x1080:FR 1920x1080:DE 1920x1080:SP 1920x1080:IT 1920x1080:PO; do
    res=${spot%%:*} lang=${spot#*:}
    out="$(mktemp_ext .png)"
    play "$res" "$lang" "ui menu-options $(engine_path "$out")" "$HUB"
    grep -q 'presented_matches_rendered=1' "$OUT" \
        || { rm -f "$out"; fail "the page at $res in $lang: the frame shown is not the frame drawn"; }
    [ -s "$out" ] || fail "no capture of the page at $res in $lang"
    rm -f "$out"
    captures=$((captures + 1))
done

pass "the page's rows come round saying their help, Voices offers $voices then None, None and Français kept in lba2.cfg, $captures captures"
