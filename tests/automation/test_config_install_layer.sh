#!/usr/bin/env bash
# The settings an install ships in its own lba2.cfg are used, and never become the player's (#495).
#
# A run reads the player's file with the install's stacked underneath, and writes its settings
# back into the player's alone. What the install gave is real for the run and is nobody's
# choice: written, it would be the player's from their first exit on, and shadow the next
# install they point the profile at. The rules are pinned key by key in tests/settings and
# tests/input_bindings; this holds the engine's own keys to them, through real exits:
#
#   1. the install's values are in force, in the first run and in the next, and none is saved
#   2. a value the run changes is saved, that one alone, and followed when it is changed back
#   3. changed and changed back before the exit, it stays the install's
#   4. a flag's value for one run, and autoexec.cfg's or a runonly's, save nothing either, and
#      cost the player nothing they chose
#   5. a command that saves at once saves, whatever the install says
#   6. a profile that names the values keeps them
#   7. pointed at another install, the profile takes that one's values
#
# The install is built here, as test_console_config_write.sh does and for its reasons.
#
# Local-only (needs the binary and retail data); skips cleanly otherwise.
# Tier: medium
TESTNAME=config_install_layer
. "$(dirname "$0")/lib.sh"
precheck

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

install="$tmp/install"
mkdir -p "$install"
# The data's own config gets no link, whatever its case: on a disk that ignores case, writing
# lba2.cfg below would follow an LBA2.CFG link and overwrite the real file.
for f in "$LBA2_GAME_DIR"/*; do
    case "$(basename "$f")" in [Ll][Bb][Aa]2.[Cc][Ff][Gg]) continue ;; esac
    ln -s "$f" "$install/$(basename "$f")" 2>/dev/null || true
done
[ -e "$install/LBA2.HQR" ] || [ -e "$install/lba2.hqr" ] ||
    skip "cannot symlink the game data (needs privileges on Windows)"

# One key of every kind the write has: the strings and numbers written one by one, rows of
# four tables, a volume, a key under its older name, and both layouts. None is at its default.
# DetailLevel is left out: Shadow is derived from it, so Shadow would be the run's.
cat >"$install/lba2.cfg" <<'CFG'
Language: Deutsch
LastSave: Installer
ConsoleToggleKey: 53
WaveVolume: 50
MusicVolume: 52
ReverseStereo: 1
AllCameras: 0
AutoCameraCenter: 1
DisplayFullScreen: 0
RenderQuality: 2
VSync: 0
MouseSensitivityX: 9
GamepadDeadzone: 7000
FollowCamEaseMs: 450
WinMode: 1
Input5_1: 9
Gamepad22: 1045
CFG
INSTALL_KEYS="Language LastSave ConsoleToggleKey WaveVolume MusicVolume ReverseStereo AllCameras
    AutoCameraCenter FollowCamera DisplayFullScreen RenderQuality VSync MouseSensitivityX
    GamepadDeadzone FollowCamEaseMs WinMode Input5_1 Gamepad22"
GET="get snd_wave; get snd_music; get movie_camera; get cam_follow; get quality; get cam_mouse_x; get cam_ease_ms; vsync"

# run <profile> <args...>: a whole run, boot to exit; the exit writes the profile's lba2.cfg.
run() {
    local d="$tmp/$1" name=$1
    shift
    mkdir -p "$d"
    ctl --user-dir "$(engine_path "$d")" --game-dir "$(engine_path "$install")" --fixed-dt 16 "$@" --tick 3 --exit \
        >"$tmp/$name.out" 2>&1 </dev/null || fail "$name: the run failed: $(tail -n 2 "$tmp/$name.out")"
    [ -f "$d/lba2.cfg" ] || fail "$name: no config was written"
}
value_of() { # value_of <profile> <key>, without the comment after it (a key's name)
    grep -aE "^[[:space:]]*$2[[:space:]]*:" "$tmp/$1/lba2.cfg" | head -1 |
        sed -E 's/^[^:]*:[[:space:]]*//; s/[[:space:]]*;.*$//; s/[[:space:]]*$//' | tr -d '\r'
}
names() { grep -qaE "^[[:space:]]*$2[[:space:]]*:" "$tmp/$1/lba2.cfg"; } # names <profile> <key>
# silent <profile> [<key> ...]: the profile names none of the install's keys but these.
silent() {
    local p=$1 key
    shift
    for key in $INSTALL_KEYS; do
        case " $* " in *" $key "*) continue ;; esac
        ! names "$p" "$key" || fail "$p: the install's $key was saved as the player's: $(value_of "$p" "$key")"
    done
}
# in_force <profile>: the install's values are what the run used.
in_force() {
    local want
    for want in 'snd_wave = 50' 'snd_music = 52' 'movie_camera = 0' 'cam_follow = 1' 'quality = 2' \
        'cam_mouse_x = 9' 'cam_ease_ms = 450' 'Vsync: OFF'; do
        tr -d '\r' <"$tmp/$1.out" | grep -qaF "[control] $want" ||
            fail "$1: the install's value is not in force: no '$want'"
    done
    grep -qaE 'Language +Deutsch' "$tmp/$1.out" || fail "$1: the install's language is not in force"
}

# --- 1. used, and not saved ---------------------------------------------------------------
run fresh --exec "$GET"
in_force fresh
silent fresh
# Control: the exit did write, a row the install does not name among the rest.
names fresh VoiceVolume || fail "the exit wrote no settings, so the check above proves nothing"
run fresh --exec "$GET"
in_force fresh
silent fresh

# --- 2. what the run changes is saved -----------------------------------------------------
run changed --exec "snd_wave 60; cam_follow 0"
[ "$(value_of changed WaveVolume)" = 60 ] || fail "a volume changed in the run was not saved"
[ "$(value_of changed FollowCamera)" = 0 ] || fail "a camera changed in the run was not saved"
silent changed WaveVolume FollowCamera
run changed --exec "snd_wave 50"
[ "$(value_of changed WaveVolume)" = 50 ] || fail "a saved volume changed back to the install's stayed at the old one"

# --- 3. changed and changed back ----------------------------------------------------------
run back --exec "snd_wave 60; snd_wave 50"
silent back

# --- 4. a flag's and autoexec.cfg's are for the run ---------------------------------------
run flags --language English --vsync on
silent flags
mkdir -p "$tmp/auto"
printf 'snd_wave 60\nvsync on\n' >"$tmp/auto/autoexec.cfg"
run auto
silent auto
grep -qa 'autoexec.cfg: WaveVolume 60 is for this run only; not saved to lba2.cfg' "$tmp/auto.out" ||
    fail "autoexec.cfg did not say its volume is for the run only"
# vsync off is the install's own value: a run-only command that sets it chooses nothing.
run only --exec "runonly snd_wave 60; runonly vsync off"
silent only
# The player's own change outlives a run-only return to the install's value.
run kept --exec "snd_wave 60; runonly snd_wave 50"
[ "$(value_of kept WaveVolume)" = 60 ] ||
    fail "a run-only command that set the install's volume cost the player theirs: '$(value_of kept WaveVolume)', want 60"
silent kept WaveVolume
grep -qa 'runonly: WaveVolume 50 is for this run only; lba2.cfg keeps 60' "$tmp/kept.out" ||
    fail "runonly did not say lba2.cfg keeps the player's volume"
# A rebind holds back its own line and saves none of the layout the install gave. The keys are
# the ones test_pad_config_columns.sh binds a stick direction to the first row with.
run rebind --exec "key enter 3 30; key 1039 3 60; key end 3 90; key enter 3 120; runonly ui config-pad"
grep -qa 'runonly: Gamepad0 1039 ; PAD_LSTICK_UP is for this run only; not saved to lba2.cfg' "$tmp/rebind.out" ||
    fail "the rebind never landed, so what follows proves nothing"
held="$(grep -ca '\[control\] runonly: .* is for this run only' "$tmp/rebind.out")"
[ "$held" = 1 ] || fail "one run-only rebind held back $held lines"
silent rebind
! names rebind Gamepad0 && ! names rebind Gamepad35_2 || fail "a run-only rebind saved the install's pad layout"

# --- 5. a command that saves at once ------------------------------------------------------
run direct --exec "vsync off"
[ "$(value_of direct VSync)" = 0 ] || fail "vsync off was not saved over an install that has it off"
silent direct VSync

# --- 6. a profile that names them ---------------------------------------------------------
# What an older build left behind: the install's values as the player's. Nothing in the file
# tells them from a choice, so they are kept.
mkdir -p "$tmp/older"
printf 'WaveVolume: 50\nLanguage: Deutsch\nConsoleToggleKey: 53\n' >"$tmp/older/lba2.cfg"
run older
for pair in "WaveVolume 50" "Language Deutsch" "ConsoleToggleKey 53"; do
    set -- $pair
    [ "$(value_of older "$1")" = "$2" ] || fail "the profile's own $1 went from '$2' to '$(value_of older "$1")'"
done
silent older WaveVolume Language ConsoleToggleKey

# --- 7. another install -------------------------------------------------------------------
printf 'Language: Italiano\nWaveVolume: 80\n' >"$install/lba2.cfg"
run fresh --exec "get snd_wave; get snd_music; get cam_follow"
for want in 'snd_wave = 80' 'snd_music = 127' 'cam_follow = 0'; do
    tr -d '\r' <"$tmp/fresh.out" | grep -qaF "[control] $want" ||
        fail "the first install's setting followed the profile to the second: no '$want'"
done
grep -qaE 'Language +Italiano' "$tmp/fresh.out" || fail "the first install's language followed the profile to the second"

pass "the install's settings were in force in every run and saved by none; what a run changed was saved, a flag's, autoexec.cfg's and a runonly's was not, and a second install answered for itself"
