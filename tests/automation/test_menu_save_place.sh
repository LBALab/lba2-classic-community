#!/usr/bin/env bash
# Where and when each save was made, under its name on the new menu's Load game page (SOURCES/
# SAVELIST.H, OPTIONS_GAME.CPP Game_SaveAbout). Every save is a copy of one, with another scene
# number, name and file time. The time zone is five hours west of UTC; on Windows, whose C library
# gives a file's time in the PC's own zone whatever TZ says, it is the PC's.
#
#   1. In each of the six Text languages, by the scene number in the file: the scene's own name if it
#      has one, else its island's, and the file's time in that language's order. A typed name stays.
#      An automatic one gives way to its island's name in that language, with the time it holds, and
#      a place the name says is not said twice.
#   2. A scene number no scene has gives no place, a file cut short after its name still has both,
#      one cut short in its name is no save, and another game's file does no harm.
#   3. The names follow the Text language when it changes in the menu.
#   4. Over a game by play's Load key: the same as at the title, and Esc goes back to the same game.
#   5. Saves of the 2023 Steam edition, and of a 64-bit build, all have a place and a date.
#   6. The words are drawn: two folders that differ in one file's time alone give pictures that
#      differ under that save's name and nowhere else.
#   7. No save's file or folder changes.
# Tier: medium
TESTNAME=menu_save_place
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "python3 needed to make the saves"
software_renderer
export LC_ALL=C
case "$(uname -s)" in MINGW* | MSYS* | CYGWIN*) ;; *) export TZ=EST5 ;; esac
CORPUS="$REPO/tests/savegame/corpus/saves"
SAVE="$CORPUS/steam_classic_2023/Anon1.LBA"
[ -f "$SAVE" ] || skip "fixture save missing: $SAVE"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# put <folder> <file> <scene> <name> <time, in that zone> [bytes kept]: a copy of Anon1
cat >"$tmp/put.py" <<'PY'
import os, struct, sys, time
src, d, name, scene, text, at = sys.argv[1:7]
b = open(src, "rb").read()
b = b[:1] + struct.pack("<i", int(scene)) + text.encode("cp850") + b[b.index(b"\0", 5):]
if len(sys.argv) > 7:
    b = b[:int(sys.argv[7])]
f = os.path.join(d, name)
open(f, "wb").write(b)
t = time.mktime(time.strptime(at, "%Y-%m-%d %H:%M"))
os.utime(f, (t, t))
PY
put() { local d=$1; shift; python3 "$(engine_path "$tmp/put.py")" "$(engine_path "$SAVE")" "$(engine_path "$d")" "$@"; }
# Scene 27 is the School of Magic, on White Leaf Desert; 42 a street of Citadel Island, with no name
# of its own; 115 one of Emerald Moon.
all="$tmp/all"
mkdir "$all"
put "$all" a.LBA 27 Alpha "2026-01-01 22:30"
put "$all" b.LBA 42 Beta "2026-01-01 22:30"
put "$all" c.LBA 42 "Citadel Island" "2026-01-01 22:30"
put "$all" d.LBA 115 "Lune d'Emeraude - 2026-05-17 14-30-59" "2026-01-01 22:30"
put "$all" e.LBA 255 Echo "2026-01-01 22:30"
put "$all" f.LBA -1 Foxtrot "2026-01-01 22:30"
put "$all" g.LBA 2147483647 Golf "2026-01-01 22:30"
put "$all" h.LBA 27 Hotel "2026-01-01 22:30" 40
put "$all" i.LBA 27 India "2026-01-01 22:30" 7
put "$all" j.LBA 27 "Juliet - 2026-05-17 14-30-01" "2026-01-01 22:30"
put "$all" k.LBA 27 "Juliet - 2026-05-17 14-30-02" "2026-01-01 22:30"
put "$all" autosave.lba 42 AUTOSAVE "2026-07-01 07:00"
printf '\003TWINSEN\0\001\002\003\004' >"$all/lba1.LBA" # the first game's: its name is at 1
printf 'no save\n' >"$all/z.LBA"
corpus="$tmp/corpus"
mkdir "$corpus"
cp "$CORPUS"/steam_classic_2023/*.[Ll][Bb][Aa] "$CORPUS"/native_port64/*.lba "$corpus"
rm "$corpus/current.lba" # with it the title has another first row
late="$tmp/late"
mkdir "$late"
put "$late" a.LBA 27 Alpha "2026-01-01 22:30"
put "$late" b.LBA 27 Beta "2026-01-01 22:30"
cp -Rp "$late" "$tmp/later"
put "$tmp/later" b.LBA 27 Beta "2026-01-02 10:48"
times() { (cd "$1" && python3 -c 'import os
for f in sorted(os.listdir(".")):
    if os.path.isfile(f): print(f, os.path.getsize(f), int(os.stat(f).st_mtime))'); }

# boot <name> <folder> <language> <script> [args]
RUNS=()
boot() {
    local name=$1 d="$tmp/run_$1" from=$2 lang=$3 text=$4
    shift 4
    mkdir -p "$d/shown"
    cp -Rp "$from" "$d/save"
    printf 'menutrace 1\nmenu_system 1\n%b' "$text" >"$d/script.cfg"
    ctl --user-dir "$(engine_path "$d")" ${lang:+--language "$lang"} --resolution 640x480 --fixed-dt 16 \
        --exec-file "$(engine_path "$d/script.cfg")" "$@" >"$d/out" 2>&1 </dev/null
    echo $? >"$d/rc"
}
run() {
    while [ "$(jobs -rp | wc -l)" -ge "${RING_JOBS:-4}" ]; do sleep 0.05; done
    RUNS+=("$1|$2")
    boot "$@" &
}
# At the title with no current save the rows are New Game, Load Game, Options Menu, Quit, each traced in
# the Text language, a page by its name in English.
LOAD='wait 6 polls\nkey enter 2\nwaitfor menu Load game\nwait 4 polls\n'
OPEN="waitfor title\nkey down 2\n$LOAD"
T=(--boot title --tick 20 --exit)
for l in EN FR DE SP IT PO; do run "$l" "$all" "$l" "${OPEN}exit\n" "${T[@]}"; done
PAGE='waitfor menu Language and interface\n'
run switch "$all" "" "${OPEN}key esc 2\nwaitfor title\nkey down 2\nwait 6 polls\nkey enter 2\nwaitfor menu Options\n\
key enter 2\n${PAGE}key right 2\nwait 6 polls\nkey esc 2\nwaitfor menu Options\nkey esc 2\nwaitfor title\nkey up 2\n${LOAD}exit\n" "${T[@]}"
run play "$all" EN "waitfor play\nkey 60 2\nwaitfor menu Load game\nkey esc 2\nwaitfor play\n" \
    --load "$(engine_path "$SAVE")" --tick 2 --dump-state "$(engine_path "$tmp/play.json")" --exit
run no_page "$all" EN '' --load "$(engine_path "$SAVE")" --tick 1 --dump-state "$(engine_path "$tmp/no_page.json")" --exit
run corpus "$corpus" EN "${OPEN}exit\n" "${T[@]}"
for d in late later; do
    run "$d" "$tmp/$d" EN "${OPEN}framedump $(engine_path "$tmp/run_$d/shown")\nwait 3 polls\nframedump off\nexit\n" "${T[@]}"
done
wait
for r in "${RUNS[@]}"; do
    n=${r%%|*} d="$tmp/run_${r%%|*}"
    [ "$(cat "$d/rc" 2>/dev/null)" = 0 ] || fail "$n: the run failed: $(tail -2 "$d/out")"
    ! grep -- '--language: invalid' "$d/out" || fail "$n: there is no such language"
    ! grep '\[INFO\] menu: problem' "$d/adeline.log" || fail "$n: the menu traced a problem"
    # 7
    diff <(times "${r#*|}") <(times "$d/save") || fail "$n: a save's file changed, came or went"
done

# listed <run>: the page's last list, "file | the name shown | the small words", in UTF-8
listed() {
    python3 - "$(engine_path "$tmp/run_$1/adeline.log")" <<'PY'
import sys
last, before = [], ""
for line in open(sys.argv[1], "rb").read().decode("cp850").splitlines():
    if line.startswith("[INFO] menu: save "):
        if not before.startswith("[INFO] menu: save "):
            last = []
        path, rest = line[len("[INFO] menu: save "):].split(" | ", 1)
        last.append(path.replace("\\", "/").split("/")[-1] + " | " + rest)
    before = line
sys.stdout.buffer.write(("\n".join(last) + "\n").encode("utf-8"))
PY
}
listed EN | grep -q ' | ' || fail "the page says nothing of its saves"

# --- 1. and 2. the six languages, and what is no place ------------------------------------------
# want <language> <School of Magic> <Citadel Island> <Emerald Moon> <1 January 2026> <1 July> <17 May>
want() {
    local lang=$1 school=$2 citadel=$3 moon=$4 jan=$5 jul=$6 may=$7 same="$3, " got
    [ "$citadel" != "Citadel Island" ] || same="" # the name says it
    got=$(listed "$lang")
    diff <(printf '%s\n' "autosave.lba | AUTOSAVE | $citadel, $jul 07:00" "a.LBA | Alpha | $school, $jan 22:30" \
        "b.LBA | Beta | $citadel, $jan 22:30" "c.LBA | Citadel Island | $same$jan 22:30" \
        "e.LBA | Echo | $jan 22:30" "f.LBA | Foxtrot | $jan 22:30" "g.LBA | Golf | $jan 22:30" \
        "h.LBA | Hotel | $school, $jan 22:30" "j.LBA | Juliet - 2026-05-17 14-30-01 | $school, $may 14:30" \
        "k.LBA | Juliet - 2026-05-17 14-30-02 | $school, $may 14:30" "d.LBA | $moon | $may 14:30") \
        <(printf '%s\n' "$got" | grep -v '^lba1.LBA ') || fail "$lang: the saves are not the ones on the left"
}
want EN "School of Magic" "Citadel Island" "Emerald Moon" 2026-01-01 2026-07-01 2026-05-17
want FR "Ecole de magie" "Ile de la Citadelle" "Lune d'Emeraude" 01/01/2026 01/07/2026 17/05/2026
want DE "Zauberschule" "Zitadelleninsel" "Smaragd-Mond" 01.01.2026 01.07.2026 17.05.2026
want SP "Escuela de magia" "Isla de la Ciudadela" "Luna de Esmeralda" 01/01/2026 01/07/2026 17/05/2026
want IT "Scuola di Magia" "Isola della Cittadella" "Luna di Smeraldo" 01/01/2026 01/07/2026 17/05/2026
want PO "Escola de Magia" "Ilha da Fortaleza" "Lua de Esmeralda" 01/01/2026 01/07/2026 17/05/2026
listed EN | grep -Eq '^lba1.LBA \| [^|]* \| [0-9-]{10} [0-9:]{5}$' || fail "the first game's save: $(listed EN | grep '^lba1')"

# --- 3. the Text language, changed in the menu --------------------------------------------------
grep -q 'menu: set text_lang=Fran' "$tmp/run_switch/adeline.log" || fail "Right on Text did not change the language"
diff <(listed FR) <(listed switch) || fail "after Text went to French the saves are not named as in French"

# --- 4. over a game -----------------------------------------------------------------------------
diff <(listed EN) <(listed play) || fail "play's Load key lists the saves otherwise than the title"
python3 - "$(engine_path "$tmp/play.json")" "$(engine_path "$tmp/no_page.json")" <<'PY' || fail "the page changed the game"
import json, sys
a, b = (json.load(open(p)) for p in sys.argv[1:3])
bad = [k for k in ("scene", "hero", "inventory", "vars", "vars_cube") if a[k] != b[k]]
if bad:
    sys.exit("they differ in: " + " ".join(bad))
PY

# --- 5. real saves ------------------------------------------------------------------------------
[ "$(listed corpus | wc -l)" -eq "$(cd "$corpus" && ls | wc -l)" ] || fail "$(listed corpus | wc -l) of the saves are listed"
# a place, or a name that is the place's
bad=$(listed corpus | grep -Ev ' \| [^|]+, [0-9-]{10} [0-9:]{5}$' | grep -Ev '^(Dome of the Slate|Emerald Moon|Francos).LBA \| [^|]* \| [0-9-]{10} [0-9:]{5}$') \
    && fail "with no place or no date: $bad"
for w in "Pearl.LBA | Pearl | Incandescent Pearl," "Mosquibees.LBA | Mosquibees | Island of the Mosquibees," \
    "single_object.lba | nat_multi | Dome of the Slate," "Oasis.LBA | Oasis | White Leaf Desert,"; do
    listed corpus | grep -qF "$w" || fail "no save reads '$w'"
done

# --- 6. what is drawn ---------------------------------------------------------------------------
last() { engine_path "$(find "$tmp/run_$1/shown" -name '*.png' | sort | tail -1)"; }
python3 - "$(engine_path "$REPO/scripts/dev")" "$(last late)" "$(last later)" <<'PY' || fail "the date is not drawn under the save's name"
import sys
sys.dont_write_bytecode = True
sys.path.insert(0, sys.argv[1])
from png_hash import decode
w, h, px, a = decode(sys.argv[2])
b = decode(sys.argv[3])[3]
spots = [(i // px % w, i // px // w) for i in range(len(a)) if a[i] != b[i]]
if not spots:
    sys.exit("the two pictures are the same")
x0, x1, y0, y1 = (f(s[i] for s in spots) for i in (0, 1) for f in (min, max))
# "2026-01-01 22:30" and "2026-01-02 10:48": the last seven of its letters, 8 pixels each, and a shadow
if x1 - x0 > 7 * 8 or y1 - y0 > 8:
    sys.exit("they differ from %d,%d to %d,%d" % (x0, y0, x1, y1))
PY

pass "a place and a date for every save, by its scene number, in six languages, at the title and over a game"
