#!/usr/bin/env bash
# Leaving a menu for another game looks on the GPU renderers as it does on software.
#
# The scene under a menu is in the GPU's target, and palette index 0 in Log is the window onto
# it. New Game used to fade to black and then show the old scene at full brightness for a moment,
# and the zoom of a loaded save was a growing hole onto the new scene at full size. No still
# capture can see either, so `framedump` writes every frame shown, and each one is compared with
# software's frame of the same number: under --fixed-dt both runs show the same frames.
#
# Outdoors (cube 42), where the scene is in the target. New Game, Load Game, Resume Game from the
# title, and in play the quick load key (F3) and the quick save key (F2) with Esc from its list,
# whose backdrop was black. A frame's difference is the average over its pixels and
# channels, after scaling to 160x120. MAX is above what the renderers differ by on a plain scene
# and under the faults (New Game 55, the quick load 34, the zooms 16).
#
# A machine where a renderer gets no device skips that renderer; LBA2_REQUIRE_GPU=1 makes
# that a failure instead. Needs Pillow.
# Tier: big
TESTNAME=gpu_menu_leave
. "$(dirname "$0")/lib.sh"
# No display needed: see test_headless_gpu.sh.
have_display() { return 0; }
precheck
python3 -c "from PIL import Image" 2>/dev/null || skip "Pillow not installed (pip install Pillow)"
SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"
unset LBA2_GPU_RENDERER

MAX=${LBA2_LEAVE_MAX:-11}
WORK="$(mktemp -d "${TMPDIR:-/tmp}/lba2-gpuleave-XXXXXX")"
trap 'rm -rf "$WORK"; _lib_cleanup' EXIT

IN='waitfor title\nkey enter 2\nwaitfor play\nwait 30\n'
MENU="${IN}key esc 2\nwaitfor title\nwait 20 polls\nkey down 2\nwaitfor cursor New Game\n"
script() { # script <walk> <frames folder>
    local dump="framedump $2\n"
    case $1 in
        new) printf '%b' "$MENU${dump}key enter 2\nwait 60 polls\nframedump off\nexit\n" ;;
        load) printf '%b' "${MENU}key down 2\nwaitfor cursor Load Game\nkey enter 2\nwait 60 polls\n${dump}key enter 2\nwaitfor play\nwait 5\nframedump off\nexit\n" ;;
        resume) printf '%b' "waitfor title\nwait 20 polls\n${dump}key enter 2\nwaitfor play\nwait 5\nframedump off\nexit\n" ;;
        quick) printf '%b' "${IN}key 60 2\nwait 60 polls\n${dump}key enter 2\nwaitfor play\nwait 5\nframedump off\nexit\n" ;;
        save) printf '%b' "${IN}${dump}key 59 2\nwait 40 polls\nkey esc 2\nwait 40 polls\nframedump off\nexit\n" ;;
    esac
}

walk() { # walk <name> <Renderer cfg value> <walk>
    local d="$WORK/$1-$3"
    mkdir -p "$d/user" "$d/frames"
    seed_menu_save_dir "$d/user" returning "$SAVE"
    printf 'Renderer: %s\nMenuSystem: 0\n' "$2" >"$d/user/lba2.cfg"
    script "$3" "$(engine_path "$d/frames")" >"$d/walk.cfg"
    timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless-gpu --no-autosave ${NO_PACE[@]+"${NO_PACE[@]}"} \
        --user-dir "$(engine_path "$d/user")" --language English --resolution 640x480 --vsync on \
        --fixed-dt 16 --boot title --exec-file "$(engine_path "$d/walk.cfg")" --tick 400 --exit \
        >"$d/log" 2>&1 </dev/null
    echo $? >"$d/rc"
}

timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --headless-gpu --no-autosave --user-dir "$(engine_path "$WORK/probe")" \
    --language English --tick 1 --exit >"$WORK/probe.log" 2>&1 \
    || skip "--headless-gpu does not run here: $(grep -m1 -iE 'headless-gpu|video|error' "$WORK/probe.log")"

WALKS="new load resume quick save"
# The runs share nothing, so they go four at a time.
for r in software:0 opengl:1 sdl3gpu:2; do
    for w in $WALKS; do
        while [ "$(jobs -rp | wc -l)" -ge 4 ]; do sleep 0.05; done
        walk "${r%%:*}" "${r#*:}" "$w" &
    done
done
wait

checked="" failures=""
for r in software opengl sdl3gpu; do
    for w in $WALKS; do
        [ "$(cat "$WORK/$r-$w/rc")" = 0 ] || fail "$r $w: the run failed: $(tail -2 "$WORK/$r-$w/log")"
    done
    [ "$r" = software ] && continue
    if ! grep -q "renderer active: $r" "$WORK/$r-new/log"; then
        [ "${LBA2_REQUIRE_GPU:-}" = 1 ] && fail "$r did not start under --headless-gpu"
        echo "note: $r did not start here, not checked"
        continue
    fi
    for w in $WALKS; do
        out=$(python3 - "$MAX" "$WORK/software-$w/frames" "$WORK/$r-$w/frames" 2>&1 <<'PY'
import os, sys
from PIL import Image, ImageChops, ImageStat
top, a, b = float(sys.argv[1]), sys.argv[2], sys.argv[3]
na, nb = sorted(os.listdir(a)), sorted(os.listdir(b))
if na != nb or len(na) < 10:
    sys.exit("%d frames, software %d" % (len(nb), len(na)))
def small(folder, name):
    return Image.open(os.path.join(folder, name)).convert("RGB").resize((160, 120), Image.BOX)
def diff(name):
    return sum(ImageStat.Stat(ImageChops.difference(small(a, name), small(b, name))).mean) / 3
worst, name = max((diff(n), n) for n in na)
print("worst frame %s of %d differs by %.1f" % (name, len(na), worst))
sys.exit(1 if worst > top else 0)
PY
        ) || failures="$failures"$'\n'"  $r $w: $out"
        echo "$r $w: $out"
    done
    checked="$checked $r"
done
[ -n "$checked" ] || skip "neither GPU renderer starts here"
[ -z "$failures" ] || fail "leaving a menu shows frames software does not (more than $MAX):$failures"

pass "New Game, Load Game, Resume Game and the quick load and save keys show software's frames under$checked"
