# shellcheck shell=bash
# Shared helpers for the CLI control-harness tests.
#
# These drive the real engine binary, so they need retail game data and a display.
# They are local-only (not part of host-only `make test`) and skip cleanly when the
# environment isn't there. Override any of these with env vars:
#
#   LBA2_BIN          path to the built binary (default: autodiscovered under build/)
#   LBA2_GAME_DIR     retail data dir containing LBA2.HQR (required)
#   LBA2_TEST_SAVE    a .lba/.LBA save for --load tests (default: first under <data>/../SAVE)
#   LBA2_TEST_TIMEOUT per-run timeout in seconds (default: 90)
#
# A hung run (timeout) is reported as a failure, never a blocked terminal.

set -u

# Collation is pinned so that a glob expands in one order everywhere. Bash sorts
# the matches by the locale's collating sequence, which is byte order under a
# typical Linux locale and case-insensitive under MSYS2, so `for save in *.LBA`
# walks a corpus in two different orders on the two platforms. A fixture that
# writes one line per file then differs from its golden by line order alone, and
# reports it as the values having changed. Only collation is pinned, not LC_ALL:
# the character encoding a test reads its fixtures in is not this file's business.
export LC_COLLATE=C

# No physical gamepad in a harness run. The engine opens every connected controller,
# with a window or without, and reads it like any other input, so a stick nudged
# while a fixture runs turns the camera or walks the hero in that run. It was found
# with a pad left plugged in beside the keyboard: a camera fixture failed once on a
# pan nobody had scripted, and passed unchanged on the rerun.
#
# SDL skips every controller except the ones this variable lists, and no device
# carries this id, so it lists none. The engine's own stand-ins (the console's
# `stick`, a session replay) do not come through SDL and are unaffected. A fixture
# that is about a real pad says so by exporting the variable empty before it
# sources this file, which is why an existing value is left alone.
export SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="${SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT-0xFFFF/0xFFFF}"

_LIB_DIR="$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")" && pwd)"
REPO="$(cd "$_LIB_DIR/../.." && pwd)"

: "${LBA2_BIN:=}"
if [ -z "$LBA2_BIN" ]; then
    # The macOS build is an app bundle, with the binary inside it.
    for _c in "$REPO/build/SOURCES/lba2cc" "$REPO/build/SOURCES/lba2" \
              "$REPO"/out/build/*/SOURCES/lba2cc "$REPO"/out/build/*/SOURCES/lba2 \
              "$REPO"/build/SOURCES/*.app/Contents/MacOS/lba2cc \
              "$REPO"/out/build/*/SOURCES/*.app/Contents/MacOS/lba2cc; do
        if [ -x "$_c" ]; then LBA2_BIN="$_c"; break; fi
    done
fi

: "${LBA2_GAME_DIR:=}"
export LBA2_GAME_DIR

: "${LBA2_TEST_SAVE:=}"
if [ -z "$LBA2_TEST_SAVE" ] && [ -n "$LBA2_GAME_DIR" ]; then
    for _s in "$LBA2_GAME_DIR/../SAVE/"*.LBA "$LBA2_GAME_DIR/../SAVE/"*.lba; do
        if [ -f "$_s" ]; then LBA2_TEST_SAVE="$_s"; break; fi
    done
fi

: "${LBA2_TEST_TIMEOUT:=90}"

# A folder of this test's own, unless the test named one first.
#
# The engine reads its settings from the player's lba2.cfg with the install's stacked
# underneath, so a fixture that doesn't isolate is comparing against whatever the
# developer plays with. Every key a surface displays or a camera consults is then an
# input the golden never declared: FollowCamera and DetailLevel move the projection
# corpus, DisplayFullScreen and VSync move the Display submenu. The goldens are all
# reproducible from a fresh folder, which is the state they were captured in, so
# handing each test one is what makes them mean anything on someone else's machine.
#
# Isolating here rather than per test because the rule only holds if it cannot be
# forgotten: a new fixture is isolated by existing, not by remembering to say so.
if [ -z "${LBA2_USER_DIR:-}" ]; then
    LBA2_USER_DIR="$(mktemp -d -t "lba2-${TESTNAME:-auto}-XXXXXX")"
    _LIB_OWNS_USER_DIR="$LBA2_USER_DIR"
fi
export LBA2_USER_DIR

# A test that installs its own EXIT trap replaces this one, in which case the folder
# is left under TMPDIR rather than removed. That is the harmless direction: those
# tests name their own folder anyway, so there is usually nothing here to remove, and
# a leaked temp dir costs less than a cleanup that fought the test's own restore.
_lib_cleanup() {
    local rc=$?
    [ -n "${_LIB_OWNS_USER_DIR:-}" ] && rm -rf "$_LIB_OWNS_USER_DIR"
    return $rc
}
trap _lib_cleanup EXIT

SKIP_RC=77 # autotools convention: a skipped test

# timeout is GNU coreutils. macOS has none of its own; Homebrew's coreutils installs it as
# gtimeout. Every run goes through it, so without one each fixture would fail on its first
# engine run with "command not found", which reads like a crash.
if ! command -v timeout >/dev/null 2>&1; then
    if command -v gtimeout >/dev/null 2>&1; then
        timeout() { gtimeout "$@"; }
    else
        timeout() { echo "timeout: not found (install GNU coreutils)" >&2; return 127; }
    fi
fi

# mktemp_ext <ext> -- a new empty temp file whose name ends in <ext> (".LBA", ".png").
#
# `mktemp --suffix` is GNU-only. macOS mktemp rejects it and prints nothing, so a fixture
# that wrote `sv="$(mktemp --suffix=.LBA)"; cp "$save" "$sv"` copied the save into the
# current folder and then loaded an empty path: it passed on the Mac without its save.
mktemp_ext() {
    local f
    f="$(mktemp "${TMPDIR:-/tmp}/lba2-XXXXXX")" || return 1
    mv "$f" "$f$1" && printf '%s\n' "$f$1"
}

# user_dir -- the folder the engine writes to for this run: saves, lba2.cfg,
# adeline.log, last_game_dir.txt. LBA2_USER_DIR when a test has isolated itself,
# otherwise the per-user default SDL picks.
#
# Tests that reach into that folder ask here rather than rebuilding the platform
# path, which they used to do by knowing the org/app SDL_GetPrefPath appends.
user_dir() {
    if [ -n "${LBA2_USER_DIR:-}" ]; then
        printf '%s\n' "${LBA2_USER_DIR%/}"
    else
        case "$(uname -s)" in
            Darwin) printf '%s\n' "$HOME/Library/Application Support/Twinsen/LBA2" ;;
            *)      printf '%s\n' "${XDG_DATA_HOME:-$HOME/.local/share}/Twinsen/LBA2" ;;
        esac
    fi
}

# engine_path -- the spelling the engine itself uses for a folder a test named.
#
# MSYS2 converts a standalone path argument on its way to a native binary, so a
# folder passed as /e/LBA2/Common is opened, recorded and reported as
# E:/LBA2/Common. A test that compares what the engine wrote down against the
# string it passed is then comparing two spellings of one folder. Elsewhere this
# is the identity, so call sites need no platform test of their own.
engine_path() { # engine_path <path>
    if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s\n' "$1"; fi
}

# norm_path -- a folder's shape, for comparing two spellings of one path.
#
# Three differences that are not differences of folder: the engine ends a path
# with the platform's separator, so a Windows run answers with a trailing
# backslash for a folder named with forward slashes; it appends components with
# a backslash there, so mixed separators are normal in its output; and text it
# writes carries CRLF, so a line read back ends in a stray CR.
norm_path() { # norm_path <path>
    printf '%s\n' "$1" | tr -d '\r' | tr '\\' '/' | sed 's|/*$||'
}

# wait_for_line <file> <regex> <pid> <seconds>: wait until <file> has a line matching
# <regex>, <pid> has exited, or <seconds> have passed; then make sure <pid> is gone.
# Returns 0 when the line showed up.
#
# For a run that never ends by itself (a dialogue that blocks the tick loop), so a fixture
# can stop as soon as the engine has written its answer instead of waiting out a timeout.
wait_for_line() {
    local file="$1" re="$2" pid="$3" left=$(($4 * 10)) found=1
    while [ "$left" -gt 0 ]; do
        if grep -qE -- "$re" "$file" 2>/dev/null; then found=0; break; fi
        kill -0 "$pid" 2>/dev/null || break
        sleep 0.1
        left=$((left - 1))
    done
    [ "$found" = 0 ] || ! grep -qE -- "$re" "$file" 2>/dev/null || found=0
    # Its children first: under run.sh --profile <pid> is the logger, with the engine below it.
    command -v pkill >/dev/null 2>&1 && pkill -KILL -P "$pid" 2>/dev/null
    kill -KILL "$pid" 2>/dev/null
    wait "$pid" 2>/dev/null
    return "$found"
}

skip() { echo "SKIP: ${TESTNAME:-test}: $*"; exit $SKIP_RC; }
fail() { echo "FAIL: ${TESTNAME:-test}: $*"; exit 1; }
pass() { echo "PASS: ${TESTNAME:-test}${1:+ — $1}"; exit 0; }

# have_display -- whether the engine can bring a window up here.
#
# Only X11 and Wayland have to be looked for. Windows and macOS hand a process
# its window server, with no environment variable to say so, so asking for
# DISPLAY there skipped every test on a machine that has a display. That is how
# the suite came to be Linux-only without anyone deciding it should be: the
# result on Windows was a clean run of nothing, which reads the same as a pass.
have_display() {
    case "$(uname -s)" in
        MINGW* | MSYS* | CYGWIN* | Darwin) return 0 ;;
    esac
    [ -n "${DISPLAY:-}" ] || [ -n "${WAYLAND_DISPLAY:-}" ] \
        || [ "${SDL_VIDEODRIVER:-}" = "dummy" ]
}

precheck() {
    [ -n "$LBA2_BIN" ] && [ -x "$LBA2_BIN" ] || skip "no binary (build it, or set LBA2_BIN)"
    [ -n "$LBA2_GAME_DIR" ] || skip "LBA2_GAME_DIR unset"
    [ -e "$LBA2_GAME_DIR" ] || skip "LBA2_GAME_DIR not found: $LBA2_GAME_DIR"
    have_display \
        || skip "no display (engine needs a window, or set SDL_VIDEODRIVER=dummy)"
}

need_save() {
    [ -n "$LBA2_TEST_SAVE" ] && [ -f "$LBA2_TEST_SAVE" ] || skip "no save fixture (set LBA2_TEST_SAVE)"
}

# software_renderer -- keep the runs on the software renderer. A GPU renderer draws the 2D UI
# its own way (#883) and hides the software renderer's rows on Display and graphics, so a
# golden or baseline taken under one is not the software one. A run that puts `renderer` in
# its commands prints the live renderer; is_software <console output> reads it back.
software_renderer() { unset LBA2_GPU_RENDERER; }

# menu_look <user folder> <0 original | 1 lba2cc> -- which menu the runs in that folder show, on the
# title's picture and in the game's font. For a fixture about one of the two menus, or one whose
# golden is a menu's: the defaults are lba2cc, Twinsun turning and Zilla Slab Bold.
menu_look() {
    mkdir -p "$1"
    printf 'MenuSystem: %d\nMenuBackground: 0\nMenuFont: 0\n' "$2" >>"$1/lba2.cfg"
}
is_software() { grep -q '^\[control\] Renderer: none' "$1"; }

# NO_PACE -- the flag that tells the engine not to hold a recording to real time, as an
# array for "${NO_PACE[@]+"${NO_PACE[@]}"}" (empty when it does not apply).
#
# A recording plays at real speed for the player making it. Fixtures record scripted
# sessions, with nobody playing, so every recording run waited out its game time on the
# wall clock: a 300-tick recording that plays a video took 47 s. --no-pace keeps the
# pinned step and drops the wait; what is recorded is the same. Every helper below passes
# it. A fixture about the pacing itself sets LBA2_PACE=1 to leave it off, and an older
# binary that does not know the flag (an A/B against a past build) is not given it.
NO_PACE=()
if [ "${LBA2_PACE:-}" != 1 ] && [ -n "$LBA2_BIN" ] && [ -x "$LBA2_BIN" ] &&
    "$LBA2_BIN" --help-all 2>/dev/null | grep -q -- '--no-pace'; then
    NO_PACE=(--no-pace)
fi

# ctl <args...> — run the harness headless, with a hard timeout.
#
# --headless (not just SDL_AUDIODRIVER=dummy) because a visible window pauses the game when
# it loses focus: a windowed test gets a stopped clock the moment you tab away, and several
# in parallel fight over focus, so results stop reproducing. It also implies --no-audio.
#
# --no-autosave because an in-game scene transition writes autosave.lba: without it, merely
# running the suite mutates the developer's own save files.
ctl() {
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless --no-autosave ${NO_PACE[@]+"${NO_PACE[@]}"} "$@"
}

# ctl_paced <args...> — ctl with the real-time pacing a recording normally gets, for the
# fixtures that measure that pacing (NO_PACE above).
ctl_paced() {
    local NO_PACE=()
    ctl "$@"
}

# ctl_headless <args...> — same as ctl but also pins SDL_VIDEODRIVER=dummy,
# Language to English, the render resolution to 640x480, and vsync on. Used
# by UI capture tests where the committed goldens were rendered under the
# dummy video driver, English UI, the engine's default 640x480 framebuffer
# and the engine's default vsync setting.
#
# --language English: without this, tests fail on machines whose local
# lba2.cfg has any other Language: key (typically Français, which is also
# the engine's default if no key is present). English matches the in-repo
# LBA2.CFG default.
#
# --resolution 640x480: pins the render resolution so cfg's ResolutionX/Y
# (which now persists per the runtime-resolution-switch work in PRs
# #237-#241/#244) doesn't shift the framebuffer dimensions out from under
# the goldens. Without this, a developer who switched to 768x480 in their
# own session would have ResolutionX=768 in cfg and all UI goldens would
# fail with mismatched dimensions on their next test run.
#
# --no-audio skips the SDL audio subsystem entirely so the dummy driver's
# nanosleep pacing (~74% of sys time on WSL2 per strace -c) doesn't run.
# Goldens are rendering-only (no audio sampling), so dropping audio init
# doesn't affect them — verified by re-running the suite with this in
# place and confirming all eight ui_* goldens stay byte-identical.
#
# --vsync on: the Display submenu prints the setting as one of its rows, so
# without this the capture reads the developer's own cfg and a machine with
# VSync: 0 fails ui_display on a golden that is correct. Pinning the setting
# doesn't slow the run down, because a --exit run drops the presentation cap
# either way (Control_Begin).
ctl_headless() {
    timeout "$LBA2_TEST_TIMEOUT" \
        "$LBA2_BIN" --headless --no-autosave --language English --resolution 640x480 \
        --vsync on ${NO_PACE[@]+"${NO_PACE[@]}"} "$@"
}

# ctl_voice <args...> — windowless like ctl, but with the audio device left open.
#
# Every other helper here disables audio, either through --headless (which implies
# --no-audio) or explicitly, because the goldens are rendering-only and the dummy
# driver's nanosleep pacing is most of a run's sys time. A test about voice playback
# cannot use any of them: with no audio device IsSamplePlaying is always false, so
# Speak() has nothing to play and every wait-for-the-line-to-finish loop falls
# straight through. That reads as a passing test of a window that never opened.
#
# SDL's dummy audio driver is what makes this cheap: no hardware, no sound, but it
# consumes the stream at real-time pace, so a sample "plays" for its natural length
# and the loops behave as they do for a player. Dummy video keeps the run windowless,
# which is the other half of what --headless was giving us.
#
# Slower than the silent helpers by however long the voice lines are, so reach for it
# only when the behaviour under test is timed against one.
ctl_voice() {
    SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
        timeout "$LBA2_TEST_TIMEOUT" \
        "$LBA2_BIN" --no-autosave --language English --resolution 640x480 "$@"
}

# have_voice — true when the resolved data dir carries the per-scene VOX banks.
#
# A VOX folder holding only <LANG>_GAM.VOX (menu voices) is a real and common state
# of an incomplete copy, and it plays menu lines while every scene line stays silent,
# so testing for the folder is not enough. Looks for a numbered bank.
have_voice() {
    local d f
    for d in "$LBA2_GAME_DIR"/VOX "$LBA2_GAME_DIR"/Common/VOX "$LBA2_GAME_DIR"/../VOX; do
        [ -d "$d" ] || continue
        # One match is enough, and every language ships its own, so this cannot be a
        # single -f test: the glob expands to all of them.
        for f in "$d"/*_000.VOX "$d"/*_000.vox; do
            [ -f "$f" ] && return 0
        done
    done
    return 1
}

# ctl_headless_cfg_driven <args...> — same as ctl_headless but does NOT
# pin --resolution. For tests that verify lba2.cfg's ResolutionX/Y is the
# actual boot-resolution source (test_res_switch_cfg.sh). Every other
# test should use ctl_headless so the boot resolution is deterministic.
ctl_headless_cfg_driven() {
    SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=dummy timeout "$LBA2_TEST_TIMEOUT" \
        "$LBA2_BIN" --language English --no-audio ${NO_PACE[@]+"${NO_PACE[@]}"} "$@"
}

# ctl_headless_at <WxH> <args...> — same as ctl_headless but renders at
# the given resolution instead of 640x480. Used by ui_compare_wide to
# capture a wider frame for centred-crop differential comparison.
ctl_headless_at() {
    local res="$1"; shift
    SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=dummy timeout "$LBA2_TEST_TIMEOUT" \
        "$LBA2_BIN" --language English --no-audio --resolution "$res" --vsync on ${NO_PACE[@]+"${NO_PACE[@]}"} "$@"
}

# seed_menu_save_dir <user-dir> <fresh|returning> [save-file]
# The boot main menu is assembled from the save directory, not from --load:
# BuildGameMainMenu (GAMEMENU.CPP) adds "Resume Game" when save/current.lba
# exists, which also shifts the whole menu's vertical centre from 275 to 335,
# and adds "Load Game" when IsExistSavedGame() finds any named save. A test
# capturing that menu therefore owns the save directory, or it renders whichever
# shape the developer's own saves happen to produce and compares it against a
# golden captured on somebody else's disk.
#
# Seeds a user directory of the test's own for one of the two states worth a
# golden: `fresh` is what a new install shows (New / Options / Quit, no
# thumbnail), `returning` is the full menu (Resume / New / Load / Options /
# Quit, thumbnail from current.lba). The caller exports LBA2_USER_DIR and owns
# the cleanup.
seed_menu_save_dir() {
    local dir="$1/save" mode="$2" save="${3:-$LBA2_TEST_SAVE}"
    mkdir -p "$dir"
    if [ "$mode" = "returning" ]; then
        # current.lba is the thumbnail and the Resume row; the named save is the
        # only thing IsExistSavedGame looks for, and its name does not matter.
        cp "$save" "$dir/current.lba"
        cp "$save" "$dir/Anon1.LBA"
    fi
}

# ui_compare <verb-args...> <golden-path>
# Runs `ctl_headless --load $LBA2_TEST_SAVE --exec "ui <verb-args>" ...` writing
# the capture to a temp file, then compares sha256 against the committed golden.
# Set LBA2_UI_REGEN=1 to copy the capture over the golden instead of comparing.
#
# An empty LBA2_TEST_SAVE runs without --load, for the one surface whose subject
# is the absence of a save: the main menu a new install shows.
ui_compare() {
    local args="" golden="" out="" shaA shaB rc=0 exclude=""
    if [ "${1:-}" = "--exclude" ]; then exclude="$2"; shift 2; fi
    while [ $# -gt 1 ]; do args="${args:+$args }$1"; shift; done
    golden="$1"
    out="$(mktemp -t "${TESTNAME:-ui}.XXXXXX.png")"
    # The verb takes the capture path as its last arg, and opens it itself, so it
    # has to be named the way the engine can open it: MSYS2 rewrites a standalone
    # path argument on its way to a native binary but not one buried in a longer
    # --exec string, which arrives verbatim as /tmp/... and cannot be created.
    if [ -n "${LBA2_TEST_SAVE:-}" ]; then
        ctl_headless --load "$LBA2_TEST_SAVE" \
            --exec "ui $args $(engine_path "$out")" \
            --fixed-dt 16 --tick 200 --exit >/dev/null 2>&1 || rc=$?
    else
        ctl_headless \
            --exec "ui $args $(engine_path "$out")" \
            --fixed-dt 16 --tick 200 --exit >/dev/null 2>&1 || rc=$?
    fi
    [ "$rc" = 0 ] || { rm -f "$out"; fail "verb 'ui $args' returned non-zero ($rc)"; }
    # Empty, not merely present: mktemp has already created the file, so -f is
    # true whether or not the engine wrote a capture into it, and the compare
    # below would go on to hash nothing and report it as a golden mismatch.
    [ -s "$out" ] || fail "no capture written for 'ui $args'"
    if [ "${LBA2_UI_REGEN:-}" = "1" ]; then
        mkdir -p "$(dirname "$golden")"
        cp "$out" "$golden"
        rm -f "$out"
        pass "regenerated golden: $(basename "$golden")"
    fi
    [ -f "$golden" ] || { rm -f "$out"; fail "golden not committed yet: $golden"; }
    if [ -n "$exclude" ]; then
        # Decoded pixels with the band blanked, rather than the file's bytes, so
        # one golden serves both platforms. png_hash refuses an exclusion that no
        # longer fits the image, which is the case where the band has moved and
        # the mask would otherwise start hiding a surface it was never aimed at.
        command -v python3 >/dev/null 2>&1 \
            || skip "python3 needed to compare 'ui $args' (its capture is masked)"
        # The excluded band is not left unwatched. Its exact pixels cannot be
        # pinned across platforms, but its shape can: the plasma strip is a ramp
        # of a dozen or so colours, a strip that failed to draw is one or two,
        # and the uninitialised texture InitPlasmaMenu exists to prevent is
        # hundreds. Any of those three is a different number.
        local band_colours
        band_colours=$(python3 "$REPO/scripts/dev/png_hash.py" "$out" \
            --count-colours "$exclude") \
            || fail "could not read the excluded band for 'ui $args'"
        if [ "$band_colours" -lt 8 ] || [ "$band_colours" -gt 64 ]; then
            fail "the excluded band of 'ui $args' holds $band_colours colours, outside 8..64: it is not a drawn plasma strip (capture at $out)"
        fi
        shaA=$(python3 "$REPO/scripts/dev/png_hash.py" "$out" --exclude "$exclude") \
            || fail "could not hash the capture for 'ui $args'"
        shaB=$(python3 "$REPO/scripts/dev/png_hash.py" "$golden" --exclude "$exclude") \
            || fail "could not hash the golden for 'ui $args'"
    else
        shaA=$(sha256sum "$out" | awk '{print $1}')
        shaB=$(sha256sum "$golden" | awk '{print $1}')
    fi
    if [ "$shaA" = "$shaB" ]; then
        rm -f "$out"
        pass "ui $args matches golden ($(basename "$golden"))"
    else
        # leave $out behind under /tmp for inspection
        fail "ui $args diverges from golden ($shaA vs $shaB; capture at $out)"
    fi
}

# ui_compare_wide <WxH> <verb-args...> <golden-path>
# Renders the same ui capture at a wider resolution and pixel-compares
# the centred (golden_w x golden_h) crop of the wide capture to the
# 640 golden. Strict: byte-identical in the crop region or fail.
#
# Only meaningful for surfaces with a cleanroom golden (captured with
# `ui --black-bg`) — otherwise the legitimate FoV-sensitive scene render
# at the wider width will appear as a diffuse diff in the crop. See
# WIDESCREEN.md "Testing posture" for the surface-by-surface picture.
#
# Requires Pillow (`pip install Pillow`); skips if missing.
# LBA2_UI_REGEN is a no-op — the 640 golden is the single source of
# truth, there is no per-width golden to regenerate.
ui_compare_wide() {
    local res="$1"; shift
    local args="" golden="" out="" py_rc exclude=""
    if [ "${1:-}" = "--exclude" ]; then exclude="$2"; shift 2; fi
    while [ $# -gt 1 ]; do args="${args:+$args }$1"; shift; done
    golden="$1"
    python3 -c "from PIL import Image" 2>/dev/null \
        || skip "Pillow not installed (pip install Pillow)"
    [ -f "$golden" ] || skip "640 golden missing — run the 640 test first: $golden"
    out="$(mktemp -t "${TESTNAME:-ui}.XXXXXX.png")"
    ctl_headless_at "$res" --load "$LBA2_TEST_SAVE" \
        --exec "ui $args $(engine_path "$out")" --fixed-dt 16 --tick 200 --exit >/dev/null 2>&1 \
        || { rc=$?; rm -f "$out"; fail "verb 'ui $args' at $res returned non-zero ($rc)"; }
    [ -s "$out" ] || fail "no capture written for 'ui $args' at $res"
    python3 - "$golden" "$out" "$exclude" <<'PY'
import sys
from PIL import Image, ImageDraw
golden = Image.open(sys.argv[1]).convert("RGB")
capture = Image.open(sys.argv[2]).convert("RGB")
exclude = sys.argv[3] if len(sys.argv) > 3 else ""
gw, gh = golden.size
cw, ch = capture.size
if cw < gw or ch < gh:
    sys.stderr.write(f"capture {cw}x{ch} smaller than golden {gw}x{gh}\n")
    sys.exit(2)
dx, dy = (cw - gw) // 2, (ch - gh) // 2
cropped = capture.crop((dx, dy, dx + gw, dy + gh))
# Blank the excluded band in both, in the golden's own coordinates: the crop has
# already put the capture on the same origin, so one rectangle covers both.
if exclude:
    x, y, w, h = (int(v) for v in exclude.split(","))
    if x + w > gw or y + h > gh:
        sys.stderr.write(f"exclusion {exclude} falls outside the {gw}x{gh} golden\n")
        sys.exit(2)
    for im in (golden, cropped):
        ImageDraw.Draw(im).rectangle([x, y, x + w - 1, y + h - 1], fill=(0, 0, 0))
gpx = golden.tobytes()
cpx = cropped.tobytes()
if gpx == cpx:
    sys.exit(0)
diff = sum(1 for i in range(0, len(gpx), 3) if gpx[i:i+3] != cpx[i:i+3])
sys.stderr.write(f"{diff} pixels differ in centred {gw}x{gh} crop (offset {dx},{dy})\n")
sys.exit(1)
PY
    py_rc=$?
    if [ "$py_rc" = 0 ]; then
        rm -f "$out"
        pass "ui $args matches centred crop of $res capture ($(basename "$golden"))"
    else
        fail "ui $args at $res diverges from 640 golden in centred crop (capture at $out)"
    fi
}

# jget <json-file> <python-expr over `d`> — print a field, e.g. jget s.json "d['scene']['cube']"
jget() {
    python3 -c "import json,sys; d=json.load(open(sys.argv[1])); print(eval(sys.argv[2]))" "$1" "$2"
}

# projrec_compare <out-file> <golden-path>
# Compares the captured projection hash to a committed golden, ignoring
# leading `#`-prefixed comment lines (so the header text can evolve without
# breaking tests — only the hashed data lines matter for regression).
# Set LBA2_PROJECTION_REGEN=1 to copy the capture over the golden instead.
projrec_compare() {
    local out="$1" golden="$2"
    [ -f "$out" ] || fail "no hash file written: $out"
    if [ "${LBA2_PROJECTION_REGEN:-}" = "1" ]; then
        mkdir -p "$(dirname "$golden")"
        cp "$out" "$golden"
        rm -f "$out"
        pass "regenerated golden: $(basename "$golden")"
    fi
    [ -f "$golden" ] || { rm -f "$out"; fail "golden not committed yet: $golden"; }
    if diff <(grep -v '^#' "$out") <(grep -v '^#' "$golden") >/dev/null; then
        rm -f "$out"
        pass "projection hash matches golden ($(basename "$golden"))"
    else
        fail "projection hash diverges from golden — see $out vs $golden"
    fi
}
