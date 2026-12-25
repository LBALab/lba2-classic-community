#!/usr/bin/env bash
# jetpack_hover: with the Protopack and the Super Jetpack, Action in flight hovers on the spot (#366).
#
# Both packs fly only while Forward is held: DoDir (OBJECT.CPP) plays the flight for the key, and
# liquids are ignored only while it plays, so letting Forward go over one drops the hero in it.
# With jetpack_hover on, the behaviour action key pressed in flight has DoDir go on as if Forward
# were held and GereObjAnim leave out the way ahead (JETHOVER.CPP); pressed again, it ends that.
#
# Test: on the Mosquibees save (scene 105), stand him on the shore, choose the pack, and with the
# real keys fly out over the lava, press Action, and let Forward go. For each pack:
#   - off, the default: he falls in and dies, the press or not;
#   - on: 10 and 80 ticks later he is on the same spot, at the same height, alive and flying.
#     Left, held between the two, has turned him. Forward then moves him on, and let go again he
#     stays where it left him. Action pressed again drops him in the lava.
# The first read of the "on" arm must be over the lava, past x 25000, else the route missed it.
#
# Local-only: needs retail data + a build + the tracked steam_classic_2023 corpus; skips cleanly
# otherwise. Each run works on a temp copy of the save.
# Tier: medium
TESTNAME=jetpack_hover
. "$(dirname "$0")/lib.sh"
precheck

SAVE="$REPO/tests/savegame/corpus/saves/steam_classic_2023/Mos attack.LBA"
[ -f "$SAVE" ] || skip "no corpus save: $SAVE"

# SDL scancodes of the shipped keys: Forward, Left, and Action (Space)
UP=82 LEFT=80 ACTION=44
PROTOPACK=4 JETPACK=8

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

fly() { # rules, pack, ticks, args... : out over the lava, Action at 300, Forward let go at 340
    local rules="$1" pack="$2" ticks="$3"
    shift 3
    rm -rf "$tmp/user" "$tmp"/*.json
    cp "$SAVE" "$tmp/s.LBA"
    mkdir "$tmp/user"
    LBA2_USER_DIR="$tmp/user" ctl_headless --load "$tmp/s.LBA" --fixed-dt 16 --exec "${rules}skipmodals 1" \
        --exec-at 30 "teleport 23600 900 10496 1024" --exec-at 40 "behaviour $pack" \
        --exec-at 140 "key $UP 200" --exec-at 300 "key $ACTION 6" "$@" --tick "$ticks" --exit >/dev/null 2>&1
}

fails=""
bad() { fails="$fails
  $1"; }

for pack in "$PROTOPACK" "$JETPACK"; do
    [ "$pack" = "$PROTOPACK" ] && name="Protopack" || name="Super Jetpack"

    fly "" "$pack" 402 --exec-at 400 "dumpstate $(engine_path "$tmp/a.json")"
    got="$(python3 -c "import json,sys
h = json.load(open(sys.argv[1]))['hero']
print('ok' if h['life'] <= 0 and h['x'] > 25000 else 'life %d at %d,%d,%d' % (h['life'], h['x'], h['y'], h['z']))" "$tmp/a.json" 2>&1 | tail -1)"
    [ "$got" = ok ] || bad "$name, off: want him dead in the lava, got $got"

    fly "jetpack_hover 1; " "$pack" 602 \
        --exec-at 350 "dumpstate $(engine_path "$tmp/a.json")" --exec-at 355 "key $LEFT 60" \
        --exec-at 420 "dumpstate $(engine_path "$tmp/b.json")" --exec-at 425 "key $UP 30" \
        --exec-at 460 "dumpstate $(engine_path "$tmp/c.json")" \
        --exec-at 520 "dumpstate $(engine_path "$tmp/d.json")" --exec-at 530 "key $ACTION 6" \
        --exec-at 600 "dumpstate $(engine_path "$tmp/e.json")"
    got="$(python3 -c "import json,math,sys
a, b, c, d, e = [json.load(open('%s/%s.json' % (sys.argv[1], n)))['hero'] for n in 'abcde']
spot = lambda h: (h['x'], h['y'], h['z'])
out = []
if a['x'] <= 25000 or a['gen_anim'] != 1 or a['life'] <= 0:
    out.append('not over the lava and flying after Forward was let go: %s life %d anim %d' % (spot(a), a['life'], a['gen_anim']))
if spot(b) != spot(a) or b['gen_anim'] != 1 or b['life'] != a['life']:
    out.append('did not stay: %s, then %s life %d anim %d' % (spot(a), spot(b), b['life'], b['gen_anim']))
turn = (b['beta'] - a['beta']) % 4096
if not 400 < turn < 2000:
    out.append('Left turned him %d' % turn)
way = math.hypot(c['x'] - b['x'], c['z'] - b['z'])
if way < 200 or c['y'] != b['y']:
    out.append('Forward moved him %d and took him from height %d to %d' % (way, b['y'], c['y']))
if spot(d) != spot(c) or d['life'] != a['life']:
    out.append('did not stay where Forward left him: %s, then %s life %d' % (spot(c), spot(d), d['life']))
if e['life'] > 0:
    out.append('still alive after the second press: %s anim %d' % (spot(e), e['gen_anim']))
print('; '.join(out) or 'ok')" "$tmp" 2>&1 | tail -1)"
    [ "$got" = ok ] || bad "$name, on: $got"
done

[ -z "$fails" ] || fail "hovering with the packs:$fails"
pass "Action hovers with both packs over lava until pressed again, and without jetpack_hover he falls in"
