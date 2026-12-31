#!/usr/bin/env bash
# ReverseStereoMusic: with Reverse stereo on, the music and the movies exchange left and right (#870).
#
# SDL's disk audio driver writes what the mixer puts out to a file, so this reads the sound
# itself and no sound card is opened. A music track and a movie are each played with the four
# pairs of ReverseStereo and ReverseStereoMusic. The captures are lined up on their first sound
# and the second that follows is compared byte for byte:
#
#   - with both on it is the plain run's with its two channels exchanged;
#   - with either off it is the plain run's: ReverseStereo alone swaps the samples, as in 1997,
#     and ReverseStereoMusic alone does nothing.
#
# The world's own sounds would play at different moments in two runs, so the effects are at
# volume 0 until the movie, which plays at the effects volume, starts. The music run is a
# recording, which the engine holds to real time: a run that is not is over before the device,
# which takes its sound in real time, has taken enough of it.
#
# Local-only: needs retail data with its music and movies, a build with the SDL sound backend
# and an SDL that has the disk driver; skips cleanly otherwise.
# Tier: big
TESTNAME=reverse_stereo_music
. "$(dirname "$0")/lib.sh"
precheck
command -v python3 >/dev/null 2>&1 || skip "python3 needed to compare the captures"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"; _lib_cleanup' EXIT # and lib.sh's, which this one replaces

# capture <name> <ReverseStereo> <ReverseStereoMusic> <engine arguments...>
capture() {
    local name=$1 rs=$2 music=$3 raw u="$tmp/$1.user"
    shift 3
    raw="$(engine_path "$tmp/$name.raw")"
    mkdir -p "$u"
    printf '%s\n' 'WaveVolume: 0' 'VoiceVolume: 0' 'MusicVolume: 127' 'MasterVolume: 127' \
        "ReverseStereo: $rs" "ReverseStereoMusic: $music" >"$u/lba2.cfg"
    # Each name as SDL3 spells it, then as SDL2 does.
    SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=disk SDL_AUDIO_DISK_OUTPUT_FILE="$raw" \
        SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE="$raw" \
        timeout "$LBA2_TEST_TIMEOUT" "$LBA2_BIN" --no-autosave --language English --resolution 640x480 \
        --user-dir "$(engine_path "$u")" "$@" --exit >"$tmp/$name.log" 2>&1 \
        || fail "$name: the engine run returned non-zero"
    [ -s "$tmp/$name.raw" ] || skip "no capture: no disk audio driver in this SDL, or no SDL sound in this build"
}

# compare.py <plain> <other>: what the second capture is to the first.
cat >"$tmp/compare.py" <<'EOF'
import sys

FRAMES = 44100  # a second


def sound(path, frame):
    data = open(path, "rb").read()
    first = next((i for i in range(0, len(data) - frame, frame) if any(data[i:i + frame])), len(data))
    return data[first:first + FRAMES * frame]


def exchanged(data, frame):
    out, half = bytearray(data), frame // 2
    for i in range(half):
        out[i::frame], out[half + i::frame] = data[half + i::frame], data[i::frame]
    return bytes(out)


found = "nothing to hear"
# A frame is two 16-bit samples on SDL3, whose device takes the mixer's format, and two 32-bit
# floats on SDL2.
for frame in (4, 8):
    plain, other = sound(sys.argv[1], frame), sound(sys.argv[2], frame)
    if not plain:
        break
    if min(len(plain), len(other)) < FRAMES * frame:
        found = "too short to compare"
    elif plain == exchanged(plain, frame):
        found = "the same on both channels"
    elif other == plain:
        found = "as it is"
        break
    elif other == exchanged(plain, frame):
        found = "exchanged"
        break
    else:
        found = "another sound"
print(found)
EOF

# check <what> <engine arguments...>
check() {
    local what=$1 rs music name want got
    shift
    capture "$what.00" 0 0 "$@"
    for name in 10 01 11; do
        rs=${name%?} music=${name#?}
        capture "$what.$name" "$rs" "$music" "$@"
        got="$(python3 "$(engine_path "$tmp/compare.py")" "$(engine_path "$tmp/$what.00.raw")" "$(engine_path "$tmp/$what.$name.raw")")"
        [ "$got" != "nothing to hear" ] || skip "no sound from the $what: is it in $LBA2_GAME_DIR?"
        want="as it is"
        [ "$name" != 11 ] || want=exchanged
        [ "$got" = "$want" ] || fail "the $what with ReverseStereo $rs and ReverseStereoMusic $music: $got, want: $want"
    done
}

check music --record "$(engine_path "$tmp/music.rec")" --exec "playmusic 7 0" --tick 260
check movie --exec "snd_music 0; snd_wave 127; playvideo LUNES1" --tick 5

pass "the music and a movie exchange left and right with both settings on, and play as they are without"
