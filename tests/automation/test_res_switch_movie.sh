#!/usr/bin/env bash
# A movie goes on at the new size when `resolution` changes it while it plays.
#
# Res_Switch makes a new Log, and PlayAcf worked out where its picture goes in Log once, at the
# movie's start: in a movie played over a scene the next frame was written into the old one, freed,
# and the game crashed. New Game's intro, with no scene loaded yet, refused the change instead.
#
#   1. A movie previewed over a scene at 640x480 and switched to 1280x720 shows, frame for frame,
#      what it shows when the game runs at 1280x720 from the start, and play goes on after it.
#   2. Changed and changed back between two frames, the size is the same but Log is not: the movie
#      goes on in the new one.
#   3. New Game's intro takes the change too.
#
# Local-only: needs retail data with its movies and a build; skips cleanly otherwise.
# Tier: medium
TESTNAME=res_switch_movie
. "$(dirname "$0")/lib.sh"
precheck
need_save
software_renderer

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT

# movie <name> <boot size> <command given while it plays>: BABY, the shortest retail movie, its
# frames after the command dumped to $tmp/<name>.
movie() {
    mkdir -p "$tmp/$1"
    printf '%s\n' "video log 1" "wait 300 polls" "$3" "wait 8 polls" \
        "framedump $(engine_path "$tmp/$1")" "wait 14 polls" "framedump off" "key esc 2" >"$tmp/$1.cfg"
    ctl_headless --load "$LBA2_TEST_SAVE" --resolution "$2" --fixed-dt 16 \
        --exec-file "$(engine_path "$tmp/$1.cfg")" --exec-at 20 "playvideo BABY" --tick 60 --exit \
        >"$tmp/$1.out" 2>&1
}

movie plain 1280x720 status || fail "the movie at 1280x720 from the start failed: $(tail -1 "$tmp/plain.out")"
grep -q "PlayAcf: playing 'BABY'" "$tmp/plain.out" \
    || skip "no BABY movie in $LBA2_GAME_DIR (the movies are on the disc)"
movie switched 640x480 "resolution 1280x720" \
    || fail "changing the size while the movie played ended the run: $(tail -1 "$tmp/switched.out")"
grep -q "^\[control\] Resolution: 1280x720" "$tmp/switched.out" || fail "the movie refused the change"
frames=0
# same <name> <plain name> <size>: every frame of the one movie is the other's.
same() {
    for f in "$tmp/$2"/*.png; do
        [ -f "$f" ] || fail "no frame of the movie was dumped"
        cmp -s "$f" "$tmp/$1/$(basename "$f")" \
            || fail "$1: frame $(basename "$f") after the change is not the one the movie shows at $3"
        frames=$((frames + 1))
    done
}
same switched plain 1280x720

movie small 640x480 status || fail "the movie at 640x480 from the start failed: $(tail -1 "$tmp/small.out")"
movie back 640x480 "resolution 1280x720; resolution 640x480" \
    || fail "changing the size and back while the movie played ended the run: $(tail -1 "$tmp/back.out")"
grep -q "^\[control\] Resolution: 640x480" "$tmp/back.out" || fail "the movie refused the change back"
same back small 640x480

mkdir -p "$tmp/fresh"
seed_menu_save_dir "$tmp/fresh" fresh
printf '%s\n' "waitfor title" "key enter 2" "wait 700 polls" "resolution 1280x720" "wait 20 polls" \
    "key esc 2" "exit" >"$tmp/intro.cfg"
ctl --user-dir "$(engine_path "$tmp/fresh")" --language English --resolution 640x480 --vsync on \
    --fixed-dt 16 --exec-file "$(engine_path "$tmp/intro.cfg")" --boot title --verbose --tick 5 --exit \
    >"$tmp/intro.out" 2>&1 || fail "changing the size in New Game's intro failed: $(tail -1 "$tmp/intro.out")"
grep -q "modal: PlayAcf 'INTRO'" "$tmp/intro.out" || fail "New Game played no intro"
grep -q "^\[control\] Resolution: 1280x720" "$tmp/intro.out" \
    || fail "New Game's intro refused the change: $(grep -m1 'Not now' "$tmp/intro.out")"

pass "$frames frames after a change are the ones a movie shows at that size, and New Game's intro takes it too"
