#!/usr/bin/env bash
# The new menu's Console row (#679, docs/plan/MENU_PLAN.md M2), the last row of Advanced and
# reset. Enter on it opens lba2cc's own console, by the device used last: the full console after a
# key, read-only after a pad button (the messages; any key or button closes it). A pad button
# closes the full one too, since a pad cannot type.
#
#   1. Down comes round Fix retail bugs, More options and Console, which says its help.
#   2. Enter opens the full console. While it is up the menu takes no key: Down moves nothing.
#      A pad's B closes it, and the menu stays on the row (B is Back on the menu: what closed the
#      console is not pressed again). Down then moves the cursor.
#   3. The pad's A opens it read-only, and neither the A still held from choosing the row nor the
#      left stick pushed (it is not a button) closes it. A key (Down) closes it without moving the
#      cursor; A opens it again and B closes it, the page still up.
#
# The console's look (the line in place of the prompt) is checked in tests/console. The version on
# the row is not read back here. No run may trace a "problem" line.
# Tier: medium
TESTNAME=menu_console
. "$(dirname "$0")/lib.sh"
precheck
export LC_ALL=C # the log holds the game font's CP850 too; every match here is by bytes

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
LOG="$(user_dir)/adeline.log"
CFG="$(user_dir)/lba2.cfg"
OUT="$(mktemp_ext .txt)"
trap 'rm -f "$OUT"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# play <console commands>: the commands run once the save has settled.
play() {
    rm -f "$LOG" "$CFG"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless --no-autosave --resolution 640x480 \
        ${NO_PACE[@]+"${NO_PACE[@]}"} --load "$(engine_path "$SAVE")" \
        --exec-at 60 "menutrace 1; menu_system 1; $1" --fixed-dt 16 --tick 400 --exit >"$OUT" 2>&1 \
        || fail "run '$1' returned non-zero"
    ! grep '^\[INFO\] menu: problem' "$LOG" || fail "the menu traced a problem"
    grep -q '\[INFO\] menu: open page=Advanced and reset' "$LOG" \
        || fail "Up and Enter on the hub did not open Advanced and reset"
}
PAGE="Advanced and reset"
# Each key waits for the menu to get where it leads: to <key> <row>; into <page>; press <key>,
# held 10 polls as a player holds it, until the menu has it.
to() { printf 'key %s 2; waitfor cursor %s; ' "$1" "$2"; }
into() { printf 'key enter 2; waitfor menu %s' "$1"; }
press() { printf 'key %s 10; waitfor menu %s; ' "$1" "$PAGE"; }
# Options, then Up round to the hub's last row and Enter; Down twice comes to Console.
OPEN="key 61 3; waitfor menu Options; $(to up "$PAGE")$(into "$PAGE")"
TO_CONSOLE="$OPEN; $(to down "Ask before overwriting")$(to down "More options")$(to down Console)"
BACK="key esc 2; waitfor menu Options; key esc 2; waitfor play" # out to the hub, then play
# What the menu did on the page, from its opening: the rows the cursor came to, the console
# opened and closed, the page closed. The help and the window are left out.
did() {
    awk -v page="$PAGE" '!open { if ($0 == "[INFO] menu: open page=" page) open = 1; next }
        /^\[INFO\] menu: (cursor|open console|close console|close page)/ { print substr($0, 14) }' "$LOG" \
        | paste -sd, -
}
said() {
    awk '/^\[INFO\] menu: cursor /{row = substr($0, 21); next}
        /^\[INFO\] menu: say / && row != "" {print row "\t" substr($0, 18); row = ""}' "$LOG"
}
help_en() { awk -F'\t' -v id="$1" '$1 == id {print $2}' "$REPO/SOURCES/MENU_HELP.TSV"; }

# 1. The page's rows, Down held until it comes round.
play "$OPEN; key down 60; waitfor menu $PAGE; $BACK"
rows=$(did | tr ',' '\n' | sed -n 's/^cursor //p' | awk '!seen[$0]++' | paste -sd, -)
want="Ask before overwriting,More options,Console,Fix retail bugs"
[ "$rows" = "$want" ] || fail "the page's rows came '$rows', want '$want'"
got=$(said | awk -F'\t' '$1 == "Console" {print $2; exit}')
want=$(help_en MENU_HELP_CONSOLE)
[ -n "$want" ] || fail "MENU_HELP.TSV has no MENU_HELP_CONSOLE"
case "$got" in "$want" | "$want @P"*) ;; *) fail "on Console the voice says '$got', not '$want'" ;; esac

# 2. The full console, from a key; Enter and B held as a player holds them.
play "$TO_CONSOLE$(press enter)$(press down)$(press pad-b)$(to down "Fix retail bugs")$BACK"
want="cursor Ask before overwriting,cursor More options,cursor Console,open console mode=full,close console,cursor Fix retail bugs,close page=$PAGE"
[ "$(did)" = "$want" ] || fail "from a key: the menu did '$(did)', want '$want'"

# 3. Read-only, from a pad. Each press is held 10 polls, as a player's is: the console checks
#    from its second frame, so a press of 2 would end before it looked.
play "$TO_CONSOLE$(press pad-a)$(press 1039)$(press down)$(press pad-a)$(press pad-b)$BACK"
want="cursor Ask before overwriting,cursor More options,cursor Console,open console mode=read-only,close console,open console mode=read-only,close console,close page=$PAGE"
[ "$(did)" = "$want" ] || fail "from a pad: the menu did '$(did)', want '$want'"

pass "Console comes round saying its help; a key opens the full console, which holds the menu's keys and a pad button closes; a pad opens it read-only, which a key or a button closes; the menu stays on the row"
