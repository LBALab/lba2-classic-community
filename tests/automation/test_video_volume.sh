#!/usr/bin/env bash
# A movie's sound must play at the sound-effect volume scaled by the master volume (#872).
#
# PlayAcf mixes a movie's audio tracks into a stream of its own (VIDEO_AUDIO_SDL.CPP). Nothing
# set that stream's gain, so movies played at full volume whatever the volume rows said, General
# included. The 1997 code gave Smacker the sound-effect volume scaled by the master volume
# (SmackVolumePan with BoundRegleTrois(0, MasterVolume, 127, SampleVolume)), and PlayAcf now gives
# the stream the same through ChangeVolumeVideoAudio, logging it under `video log 1`.
#
# Test: with effects at 100 and master at 64, play the shortest retail movie with audio on (SDL's
# dummy driver, ctl_voice) and read the volume PlayAcf gave its stream: 64 * 100 / 127 = 50, which
# neither row gives alone. Before the fix there is no volume line at all. That the volume reaches
# the stream's gain is test_sdl_audio_playback's part (host_quick).
#
# Local-only: needs retail data with its movies and a build; skips cleanly otherwise.
# Tier: medium
TESTNAME=video_volume
. "$(dirname "$0")/lib.sh"
precheck

out="$(ctl_voice --exec "video log 1; snd_wave 100; snd_master 64; playvideo BABY" --tick 5 --exit 2>&1)" \
    || fail "engine run failed"

printf '%s\n' "$out" | grep -q "PlayAcf: playing 'BABY'" \
    || skip "no BABY movie in $LBA2_GAME_DIR (the movies are on the disc)"

line="$(printf '%s\n' "$out" | grep -F '[control] [VIDEO] volume' | head -1)"
[ -n "$line" ] || fail "PlayAcf gave the movie's stream no volume"
volume="$(printf '%s\n' "$line" | sed -n 's/.*\[VIDEO\] volume \([0-9]*\) .*/\1/p')"
[ "$volume" = "50" ] \
    || fail "movie volume $volume, want 50 (effects 100 scaled by master 64): $line"

pass
