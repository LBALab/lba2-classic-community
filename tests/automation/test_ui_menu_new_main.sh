#!/usr/bin/env bash
# ui menu-main with `menu_system` on lba2cc: the new menu's game menu as a returning player sees
# it at the title, with the current save's picture over Resume Game, byte-compared to the
# committed golden. The save folder is this test's own, as in test_ui_menu_main.sh. The cursor
# row's plasma is left out of the compare.
#
# Regenerate the golden with: LBA2_UI_REGEN=1 bash tests/automation/test_ui_menu_new_main.sh
# Tier: small
TESTNAME=ui_menu_new_main
. "$(dirname "$0")/lib.sh"
precheck

LBA2_TEST_SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
GOLDEN="$REPO/tests/savegame/corpus/baselines/ui/menu_new_main_Anon1.png"

[ -f "$LBA2_TEST_SAVE" ] || skip "fixture save missing: $LBA2_TEST_SAVE"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
export LBA2_USER_DIR="$tmp/user"
seed_menu_save_dir "$LBA2_USER_DIR" returning
printf 'MenuSystem: 1\n' >"$LBA2_USER_DIR/lba2.cfg"

ui_compare --exclude 46,131,549,49 "menu-main" "$GOLDEN"
