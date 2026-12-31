#!/usr/bin/env bash
# A film that cannot be played is passed over, and the game goes on (#980).
#
# PlayAcf quit the game, as 1997 did to ask for the CD, when a film did not open or was not
# 320x200. A damaged VIDEO.HQR then ended the session at the first cutscene.
#
# Test: BABY, the shortest retail film, alone in a small VIDEO.HQR, whole and damaged three ways:
# trees that never end (does not open), a picture 320x196 (opens, wrong size) and a sound record
# longer than its frame (stops while it plays). A console command after the film has to run.
#
# Local-only: needs retail data with its movies and a build; skips cleanly otherwise.
# Tier: medium
TESTNAME=damaged_movie
. "$(dirname "$0")/lib.sh"
precheck

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

list="$(ctl --exec "listvideos" --tick 2 --exit 2>&1)" || fail "engine run failed"
index="$(printf '%s\n' "$list" | sed -n 's/.*  \([A-Za-z0-9_]*\.[Ss][Mm][Kk]\)[[:space:]]*$/\1/p' |
    grep -n -i '^BABY\.' | head -1 | cut -d: -f1)"
bank="$(ls "$LBA2_GAME_DIR"/[Vv][Ii][Dd][Ee][Oo]/[Vv][Ii][Dd][Ee][Oo].[Hh][Qq][Rr] 2>/dev/null | head -1)"
[ -n "$index" ] && [ -n "$bank" ] || skip "no BABY movie file in $LBA2_GAME_DIR"

for how in whole trees size sound; do
    mkdir -p "$tmp/$how/VIDEO"
    for f in "$LBA2_GAME_DIR"/*; do
        case "$(basename "$f")" in [Vv][Ii][Dd][Ee][Oo]) continue ;; esac
        ln -s "$f" "$tmp/$how/$(basename "$f")" 2>/dev/null || true
    done
    [ -e "$tmp/$how/LBA2.HQR" ] || [ -e "$tmp/$how/lba2.hqr" ] ||
        skip "cannot symlink the game data (needs privileges on Windows)"
    python3 - "$bank" "$((index - 1))" "$how" "$tmp/$how/VIDEO/VIDEO.HQR" <<'PY' || fail "could not make the $how film"
import struct, sys
bank, index, how, out = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
with open(bank, "rb") as f:
    table = struct.unpack("<I", f.read(4))[0]
    f.seek(4 * index)
    f.seek(struct.unpack("<I", f.read(4))[0])
    head = f.read(10)
    size, packed, method = struct.unpack("<IIH", head)
    film = bytearray(f.read(size))
assert method == 0 and film[:3] == b"SMK"
frames, = struct.unpack_from("<I", film, 12)
trees = 104 + 5 * (frames + (film[20] & 1))
first = trees + struct.unpack_from("<I", film, 52)[0]
if how == "trees":
    film[trees:trees + 4096] = b"\xff" * 4096
elif how == "size":
    struct.pack_into("<I", film, 8, 196)
elif how == "sound":
    fifth = first + sum(s & ~3 for s in struct.unpack_from("<5I", film, 104))
    film[fifth:fifth + 8] = b"\xff" * 8
with open(out, "wb") as f:
    f.write(struct.pack("<I", table) * (table // 4) + head + film)
PY
    out="$(ctl --game-dir "$tmp/$how" --exec "video log 1; playvideo BABY; get snd_master" --tick 5 --exit 2>&1)" ||
        fail "$how: the engine run failed"
    printf '%s\n' "$out" | grep 'snd_master' >/dev/null || fail "$how: the game ended at the film"
    printf '%s\n' "$out" | grep "cannot be played, going on" >/dev/null && passed=yes || passed=no
    case "$how" in trees | size) want=yes ;; *) want=no ;; esac
    [ "$passed" = "$want" ] || fail "$how: passed over: $passed, want $want"
done

pass "the game goes on after a film with damaged trees, size or sound"
