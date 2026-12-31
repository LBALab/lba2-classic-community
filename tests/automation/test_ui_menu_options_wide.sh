#!/usr/bin/env bash
# ui menu-options @ 768x480: re-renders the in-game options/pause menu at the
# Steam Deck render width and asserts the centred 640x480 crop of the capture
# is byte-identical to the existing 640 golden.
#
# Pairs with test_ui_menu_options.sh (640 pinned). Relies on the 640 golden
# being cleanroom (--black-bg, scene-free); strict byte-identical wouldn't
# survive scene bleed at the wider FoV.
# Tier: small
TESTNAME=ui_menu_options_wide
. "$(dirname "$0")/lib.sh"
precheck

LBA2_TEST_SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
GOLDEN="$REPO/tests/savegame/corpus/baselines/ui/menu_options_Anon1.png"

[ -f "$LBA2_TEST_SAVE" ] || skip "fixture save missing: $LBA2_TEST_SAVE"

# Same plasma-strip exclusion as test_ui_menu_options.sh, in the 640 golden's
# coordinates: the centred crop has already put both images on one origin.
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
export LBA2_USER_DIR="$tmp/user"
menu_look "$LBA2_USER_DIR" 0

ui_compare_wide "768x480" --exclude 46,43,549,49 "--black-bg menu-options" "$GOLDEN"
