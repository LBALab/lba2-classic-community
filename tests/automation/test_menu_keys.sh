#!/usr/bin/env bash
# The new menu's Keys and buttons page (SOURCES/OPTIONS/OPTIONS_KEYS.CPP, docs/plan/MENU_PLAN.md
# M6), walked by its keys, and by a pad's buttons, from play.
#
#   1. The seven groups come round, each saying its help. A group's page binds a free key at once,
#      clears with Del, and Right goes to the second key. Esc while it waits keeps the old key,
#      and so do time and the right mouse button.
#   2. A key another action has asks first, No first: No changes nothing, Yes swaps the two. Del
#      on the groups asks, then puts the device shown back and leaves the other alone.
#   3. lba2.cfg keeps what was chosen, and the next run reads it.
#   4. Opened with a pad the page shows the pad, and its button names; Tab, or View, shows the
#      other device. Start is Menus' and cannot be changed or cleared; Start cancels the wait. A
#      button is bound without a keyboard, and the press that bound it does nothing else.
#   5. Captures in the six Text languages, the frame shown the frame drawn.
#
# No run may trace a "problem" line.
# Tier: big
TESTNAME=menu_keys
. "$(dirname "$0")/lib.sh"
precheck
export LC_ALL=C # the log holds the game font's CP850 too; every match here is by bytes

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
LOG="$(user_dir)/adeline.log"
CFG="$(user_dir)/lba2.cfg"
OUT="$(mktemp_ext .txt)"
trap 'rm -f "$OUT" "${out:-}"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# play <resolution> <language> <console commands> [walk]: as test_menu_controls.sh's. KEEP=1 keeps
# the lba2.cfg of the run before.
DEVICES="devices pad none; devices mouse present"
play() {
    local walkargs=()
    [ -n "${4:-}" ] && walkargs=(--exec "$4")
    rm -f "$LOG"
    [ -n "${KEEP:-}" ] || rm -f "$CFG"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless --no-autosave --language "$2" \
        --resolution "$1" --vsync on ${NO_PACE[@]+"${NO_PACE[@]}"} --load "$(engine_path "$SAVE")" \
        --exec-at 60 "menutrace 1; menu_system 1; $DEVICES; $3" ${walkargs[@]+"${walkargs[@]}"} --fixed-dt 16 --tick 400 --exit >"$OUT" 2>&1 \
        || fail "run '$3' at $1 in $2 returned non-zero"
    ! grep -q -- '--language: invalid' "$OUT" || fail "--language $2 was refused"
    ! grep '^\[INFO\] menu: problem' "$LOG" || fail "the menu traced a problem"
    grep -q '\[INFO\] menu: open page=Keys and buttons' "$LOG" || fail "the walk did not open Keys and buttons at $1"
}
to() { printf 'key %s 2; waitfor cursor %s; ' "$1" "$2"; }
into() { printf 'key %s 2; waitfor menu %s; ' "${2:-enter}" "$1"; }
# press <key>...: each pressed and let go, for what leaves the page and the cursor where they are.
press() {
    local k
    for k; do printf 'key %s 2; wait 6 polls; ' "$k"; done
}
HUB="waitfor menu Options; $(to down "Display and graphics")$(to down Sound)$(to down "Controls and camera")\
$(into "Controls and camera")"
OPEN="key 61 3; $HUB$(into "Keys and buttons")"
OUTWARD="key esc 2; waitfor menu Controls and camera; key esc 2; waitfor menu Options; key esc 2; waitfor play"
BACK="$(into "Keys and buttons" esc)$OUTWARD"
Z=29 X=27 Q=20 F10=67 # scancodes

# What the page did: the device it opened on, the bindings, the waits, the questions.
did() {
    awk '!open { if ($0 == "[INFO] menu: open page=Controls and camera") open = 1; next }
        sub(/^\[INFO\] menu: (bind |wait |kept|fixed|ask |answer |defaults |device )/, "&") {
            sub(/^\[INFO\] menu: /, ""); print }' "$LOG" | paste -sd'|' -
}
want_did() { # want_did <what> <trace>
    local got
    got=$(did)
    [ "$got" = "$2" ] || fail "$1 traced '$got', want '$2'"
}
cfg_has() { tr -d '\r' <"$CFG" | sed "s| *;.*||" | grep -qx "$1" || fail "lba2.cfg does not hold $1 ($(tr -d '\r' <"$CFG" | grep "^${1%%:*}:"))"; }
help_en() { awk -F'\t' -v id="$1" '$1 == id {print $2}' "$REPO/SOURCES/MENU_HELP.TSV"; }
said() { grep -qF "[INFO] menu: say $1" "$LOG" || fail "$2: the voice did not say '$1'"; }

# 1. The groups, then Forward's keys.
play 640x480 English "$OPEN$(to down Actions)$(to down Behaviors)$(to down Weapons)$(to down "Magic and items")\
$(to down Camera)$(to down Menus)$(to down Movement)$OUTWARD"
for g in MOVEMENT ACTIONS BEHAVIORS WEAPONS MAGIC_ITEMS CAMERA MENUS; do
    said "$(help_en MENU_HELP_$g)" "the group $g"
done
play 640x480 English "$OPEN$(into Movement)$(press enter $Z right enter $Q left delete enter esc)$BACK"
want_did "binding Forward" "device Keyboard|wait for a key|bind Forward, Key 1: Z|wait for a key|bind Forward, Key 2: Q|\
bind Forward, Key 1: nothing|wait for a key|kept"
cfg_has "Input0_1: 0"
cfg_has "Input0_2: $Q"
# Left alone, the wait gives up, and the menu goes on taking keys.
play 640x480 English "$OPEN$(into Movement)key enter 2; wait 1500 polls; $(to down Back)$BACK"
want_did "a wait left alone" "device Keyboard|wait for a key|kept"

# The right button keeps the old key too, and leaves no page. (Where the pointer is cannot be scripted.)
play 640x480 English "$OPEN$(into Movement)$(press enter)mouse 0 0 2 2; wait 8 polls; $(to down Back)$BACK"
want_did "the right button" "device Keyboard|wait for a key|kept"

# 2. X is Dodge's, in the same group: No, then Yes. The up arrow Forward had is Dodge's then.
play 640x480 English "$OPEN$(into Movement)$(press enter $X enter enter $X down enter)$BACK"
want_did "a key in use" "device Keyboard|wait for a key|ask swap key|answer no|wait for a key|ask swap key|answer yes|\
bind Dodge, Key 1: Up|bind Forward, Key 1: X"
said "<X> is on Dodge." "the question"
# From an empty cell the holder is left without; from another group the question names it.
play 640x480 English "$OPEN$(into Movement)$(to up Dodge)$(press right enter $F10 esc)$BACK"
said "<F10> is on Game menu, in Menus." "the question"
# The reset is the keyboard's alone.
DEVICES="devices pad xbox; devices mouse present"
play 640x480 English "$OPEN$(into Movement)$(press enter $Z tab delete tab)$(into "Keys and buttons" esc)$(press delete enter delete down enter)$OUTWARD"
want_did "the reset" "device Keyboard|wait for a key|bind Forward, Key 1: Z|device Gamepad|bind Forward, Button 1: nothing|device Keyboard|\
ask reset keys|answer no|ask reset keys|answer yes|defaults Keyboard"
cfg_has "Input0_1: 82"
cfg_has "Gamepad0: 0"

# The press that brings the question does not step its answer, however long it is held: Forward's
# Up on Camera up, then Enter.
play 640x480 English "$OPEN$(to up Menus)$(to up Camera)$(into Camera)$(to down "Turn camera")$(to down "Camera up")\
$(press enter)key up 200; wait 210 polls; $(press enter)$BACK"
want_did "a key held on the question" "device Keyboard|wait for a key|ask swap key|answer no"
! grep '^\[INFO\] menu: cursor Yes' "$LOG" || fail "the key held on the question stepped its answer"
# Enter and Esc in one frame: the page closes and its wait with it.
play 640x480 English "$OPEN$(into Movement)key enter 2; key esc 2; waitfor menu Keys and buttons; $(to down Actions)\
$(into Actions)$(to down "Talk and search")$BACK"
want_did "Enter and Esc at once" "device Keyboard|wait for a key"
# Enter as Game menu's second key still does what it does in the menu, and only that.
play 640x480 English "$OPEN$(to up Menus)$(into Menus)$(press right enter enter down enter)$(into "Keys and buttons" esc)\
$(to down Movement)$(into Movement)$(to down Back)$BACK"
want_did "Enter on Game menu" "device Keyboard|wait for a key|ask swap key|answer yes|bind Recenter, Key 1: nothing|bind Game menu, Key 2: Enter"
# Wide, Left held stops at the first key.
play 1920x1080 English "$OPEN$(into Movement)$(press right)key left 120; wait 130 polls; $(to down Back)$BACK"

# 3. The next run has the binding: Forward's Z is known to Back, and nothing else moved.
DEVICES="devices pad none; devices mouse present"
play 640x480 English "$OPEN$(into Movement)$(press enter $Z)$BACK"
before=$(tr -d '\r' <"$CFG" | grep -E '^(Input|Gamepad)[0-9]')
KEEP=1 play 640x480 English "$OPEN$(into Movement)$(to down Back)$(press enter $Z enter)$BACK"
said "<Z> is on Forward." "the next run"
[ "$(tr -d '\r' <"$CFG" | grep -E '^(Input|Gamepad)[0-9]')" = "$before" ] || fail "the bindings in lba2.cfg moved on a run that changed none"

# 4. A pad: A confirms and B goes back on an Xbox pad. X is Clear, View the other device.
DEVICES="devices pad xbox; devices mouse present"
PADOPEN="key 61 3; $HUB$(into "Keys and buttons" pad-a)"
PADBACK="$(into "Keys and buttons" pad-b)$OUTWARD"
play 640x480 English "$PADOPEN$(to up Menus)$(into Menus pad-a)$(press pad-a pad-x right pad-a pad-start pad-a pad-y down pad-a)$PADBACK"
want_did "Game menu's buttons" "device Gamepad|fixed|fixed|wait for a button|kept|wait for a button|ask swap button|answer yes|\
bind Inventory, Button 1: nothing|bind Game menu, Button 2: Y"
said "<MENU> always opens the game menu, so it can't be changed." "Start on Game menu"
said "Press a button, or <MENU> to keep it." "the wait for a button"
cfg_has "Gamepad6: 0"
# B, which goes back, can be bound: the press that binds it leaves no page.
play 640x480 English "$PADOPEN$(into Movement pad-a)$(press right pad-a pad-b down pad-a)$PADBACK"
want_did "binding B" "device Gamepad|wait for a button|ask swap button|answer yes|bind Recenter, Button 1: nothing|\
bind Forward, Button 2: B"
# Each kind of pad has its own names, and the one marked A confirms.
DEVICES="devices pad playstation; devices mouse present"
play 640x480 English "$PADOPEN$(into Movement pad-a)$(press pad-a pad-y)key esc 2; waitfor menu Movement; $PADBACK"
said "<TRIANGLE> is on Inventory, in Actions." "a PlayStation pad"
DEVICES="devices pad nintendo; devices mouse present"
play 640x480 English "key 61 3; $HUB$(into "Keys and buttons" pad-b)$(into Movement pad-b)$(press pad-b pad-y)key esc 2; waitfor menu Movement; $(into "Keys and buttons" pad-a)$OUTWARD"
said "<X> is on Inventory, in Actions." "a Nintendo pad"

# A stick is bound once held one way: not by a spring of it, nor by a push between two ways.
DEVICES="devices pad xbox; devices mouse present"
LSUP=1039 LSLEFT=1041 RSUP=1043 # scancodes
play 640x480 English "$PADOPEN$(into Movement pad-a)$(press pad-a)\
key $LSUP 1; wait 30 polls; key $LSUP 60; key $LSLEFT 60; wait 90 polls; $(press pad-start pad-a)key $RSUP 200; wait 220 polls; $(press pad-b)$PADBACK"
want_did "a stick" "device Gamepad|wait for a button|kept|wait for a button|ask swap button|answer no (esc)"

# 5. A group's page in every Text language, on the keyboard and on the pad.
DEVICES="devices pad nintendo; devices mouse present"
captures=0
for spot in 640x480:EN 1920x1080:EN 640x480:FR 640x480:DE 640x480:SP 640x480:IT 640x480:PO; do
    res=${spot%%:*} lang=${spot#*:}
    out="$(mktemp_ext .png)"
    play "$res" "$lang" "ui menu-options $(engine_path "$out")" "$HUB$(into "Keys and buttons" pad-b)waitfor cursor Movement; $(into Movement pad-b)"
    grep -q 'presented_matches_rendered=1' "$OUT" || fail "the page at $res in $lang: the frame shown is not the frame drawn"
    [ -s "$out" ] || fail "no capture of the page at $res in $lang"
    rm -f "$out"
    captures=$((captures + 1))
done

pass "the groups come round, keys and buttons bind, clear, swap when asked and reset a device at a time, lba2.cfg keeps them, Start stays on the game menu, each pad's names, $captures captures"
