#!/usr/bin/env bash
# The settings the console could not name until they were given one: the 1997 game's detail
# level, shadows, movie size and movie camera, and the port's window and menu mouse.
#
# The console and lba2.cfg are two ends of one row. Each name reads what the file held, a
# write is what the file keeps, and a value out of range is brought in from either end. The
# detail level is applied when it is written: the shadows follow it.
#
# Local-only (needs the binary and retail data); skips cleanly otherwise.
# Tier: small
TESTNAME=console_setting_names
. "$(dirname "$0")/lib.sh"
precheck

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

run() { # run <folder> <commands>
    ctl_headless --user-dir "$1" --exec "$2" --fixed-dt 16 --tick 3 --exit 2>&1
}
cfg_is() { # cfg_is <folder> <key> <value>
    local got
    got=$(tr -d '\r' <"$1/lba2.cfg" | sed -nE "s/^[[:space:]]*$2[[:space:]]*:[[:space:]]*([^[:space:]]*).*/\1/p" | head -1)
    [ "$got" = "$3" ] || fail "lba2.cfg should hold $2: $3, got '$got'"
}
said() { # said <output> <line>
    grep -qaF -- "$2" <<<"$1" || fail "the console should say '$2'; it said: $(grep -a ' = ' <<<"$1")"
}

# name key default other
ROWS="gfx_detail DetailLevel 3 1
gfx_movie_size FullScreen 1 0
gfx_fullscreen DisplayFullScreen 1 0
movie_camera AllCameras 1 0
menu_mouse MenuMouse 1 0"

# --- the console reads what the file held, and the file keeps what it writes ---
r="$tmp/read" w="$tmp/write"; mkdir -p "$r" "$w"
gets="" sets=""
while read -r name key def other; do
    printf '%s: %s\n' "$key" "$other" >>"$r/lba2.cfg"
    printf '%s: %s\n' "$key" "$def" >>"$w/lba2.cfg"
    gets="$gets get $name;" sets="$sets $name $other;"
done <<<"$ROWS"
read_out=$(run "$r" "$gets") || fail "the reads exited non-zero"
run "$w" "$sets" >/dev/null || fail "the writes exited non-zero"
while read -r name key def other; do
    said "$read_out" "$name = $other"
    cfg_is "$w" "$key" "$other"
done <<<"$ROWS"

# --- the detail level is applied at once, and shadows can be set apart from it --
u="$tmp/detail"; mkdir -p "$u"; printf 'DetailLevel: 3\n' >"$u/lba2.cfg"
out=$(run "$u" "gfx_detail 0; get gfx_shadow") || fail "the detail run exited non-zero"
said "$out" "gfx_shadow = 1"
out=$(run "$u" "gfx_detail 3; gfx_shadow 0; get gfx_shadow; get gfx_detail") || fail "the shadow run exited non-zero"
said "$out" "gfx_shadow = 0"
said "$out" "gfx_detail = 3"

# --- out of range ---------------------------------------------------------------
# A movie camera of 2 was kept as 2, which the menu row could never switch off.
u="$tmp/range"; mkdir -p "$u"; printf 'AllCameras: 2\n' >"$u/lba2.cfg"
out=$(run "$u" "get movie_camera; gfx_detail 9; get gfx_detail; gfx_shadow 9; get gfx_shadow") ||
    fail "the range run exited non-zero"
said "$out" "movie_camera = 1"
said "$out" "gfx_detail = 3"
said "$out" "gfx_shadow = 3"
cfg_is "$u" AllCameras 1

# --- menu_mouse in an open menu ---------------------------------------------------
# Today's Sound volume page, the cursor on its first volume. Notches turned with the mouse off
# stay unread; they must not land on the volume when it comes back on, and the next one must.
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
if [ -f "$SAVE" ]; then
    volumes() { # volumes <commands on the page>: every volume after them
        local dir out
        dir="$(mktemp -d "$tmp/mouse.XXXXXX")"
        printf 'MenuSystem: 0\nMasterVolume: 64\nWaveVolume: 64\nVoiceVolume: 64\nMusicVolume: 64\n' >"$dir/lba2.cfg"
        out=$(timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless --no-autosave --user-dir "$(engine_path "$dir")" \
            --language English --resolution 640x480 --load "$(engine_path "$SAVE")" --fixed-dt 16 --tick 400 --exit \
            --exec-at 60 "key 61 3; waitfor cursor Return to the game; key down 2; waitfor cursor Display; key down 2; wait 10 polls; key enter 2; waitfor cursor Return to previous menu; key down 2; wait 10 polls; onscreen; $1 get snd_master; get snd_wave; get snd_voice; get snd_music; exit" 2>&1)
        grep -a 'onscreen: \|snd_[a-z]* = ' <<<"$out" | paste -sd, -
    }
    still=$(volumes "")
    grep -q 'snd_master = 64' <<<"$still" || fail "the Sound volume page was not reached: $still"
    turned=$(volumes "wheel 5; wait 20 polls;")
    [ "$turned" != "$still" ] || fail "the wheel moves no volume on '$still', so this check sees nothing"
    [ "$(volumes "menu_mouse 0; wheel 5; wait 20 polls; menu_mouse 1; wait 20 polls;")" = "$still" ] ||
        fail "the wheel turned with the menu mouse off landed when it came back on: $(volumes "menu_mouse 0; wheel 5; wait 20 polls; menu_mouse 1; wait 20 polls;"), want $still"
    [ "$(volumes "menu_mouse 0; wait 5 polls; menu_mouse 1; wheel 5; wait 20 polls;")" = "$turned" ] ||
        fail "the wheel does not work once the menu mouse is back on"
fi

pass "the named settings read, write, clamp and apply"
