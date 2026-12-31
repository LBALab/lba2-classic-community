# Music state machine

How the game decides *what music plays and when*: the track routing, the
`PlayMusic` decision, the deferred-switch queue, and the stream backend that
turns a CD/jingle request into audio. This is the layer that produced #353-#355
and the resume-silence regression.

For the retail assets, the full AIL contract, SFX/ambience/voice scripting, and
diagnostic logging, see [AUDIO.md](AUDIO.md). For the clocks the fades and the
defer window run on, see [TIMING.md](TIMING.md).

## Two eras, one stream

The 1997 engine mixed **redbook CD tracks** with short **streamed ADPCM jingles**.
The SDL port keeps the `CDROM` build define on (it is set in
`SOURCES/CMakeLists.txt`), so the CD code paths are compiled in, but there is no
CD hardware. **Every track, CD or jingle, is one SDL audio stream** (a WAV, its
OGG transcode, or raw sectors read out of a mounted disc image), and there is a
single stream device at a time. `PlayMusic` sends both track tables through
`PlayJingle`, so where the bytes come from is decided below it, by
`PlayStream`'s resolution order. `CD.CPP PlayCD` is no longer on that path.

Layers:

| Layer | File | Role |
|-------|------|------|
| Game state machine | `SOURCES/MUSIC.CPP` | routing, the `PlayMusic` decision, the `NextMusic` queue, fades, pause/resume orchestration |
| Redbook shim | `LIB386/AIL/SDL/CD.CPP` | `PlayCD` -> `Track%02d.wav`; off the music path, kept for the AIL interface |
| Stream backend | `LIB386/AIL/SDL/STREAM.CPP` | one `SDL_AudioStream`, WAV/OGG decode, the park/resume model |
| Park decision seam | `LIB386/H/AIL/STREAM_PARK.H` | the pure pause/resume/focus decisions, host-tested |

## Track routing

`PtrTrackCD[num]` maps a logical track index to a byte: the top bit `JINGLE`
(`0x80`) marks a streamed jingle, the low 7 bits (`MUSIC` mask, `0x7F`) are the
track/jingle number. Two layouts, selected by `DistribVersion` in `InitTabTracks`:

- **EU** (`EA_VERSION`/`UNKNOWN_VERSION`) -> `TrackCD`: every entry is `JINGLE`,
  so everything streams. `FirstCDTrack = 6`.
- **US** (default) -> `TrackCDUS`: the first entries (`Track01`-`Track06`) are
  plain CD tracks, the rest are jingles. `FirstCDTrack` differs.

`PlayMusic` reads `PtrTrackCD[num]` and calls `PlayJingle` with the music number
either way. The `JINGLE` flag is no longer consulted: it distinguished CD audio
from a file, which now matters only to `PlayStream`'s resolution order. `PlayJingle(n)` streams `ListJingle[n - FIRST_JINGLE + 1] + ".WAV"`
(`FIRST_JINGLE = 2`); the `ListJingle` table holds the `JADPCM*` / `TADPCM*`
basenames. `GetNumJingle` reverses it: it strips the path and extension from the
playing stream name and matches it back to a `ListJingle` index, so `GetMusic`
can report which jingle is playing.

## The PlayMusic decision

`PlayMusic(num, playit)` is the heart of the state machine. `num` is the track
index; `playit` (a.k.a. force) chooses immediate replacement over deferral.

```
NextMusic = -1
cur = (playit OR StopLastMusic) ? 0 : GetMusic()   // what is playing now (0 = nothing)
StopLastMusic = playit
if cur == 0:                                        // nothing playing (or forced)
    if !playit OR GetMusic() != this-track:         // don't restart the exact same track
        StopMusic(); PlayJingle(this-track)          // play now
else:                                               // something else is playing
    if cur != this-track:
        NextMusic = num                             // DEFER (queue for later)
NextMusicTimer = now + TEST_MUSIC_TEMPO             // 2000 ms
```

The matrix that falls out of this (all covered by tests, see below):

| Situation | Result |
|-----------|--------|
| Nothing playing, soft request | plays now |
| Same track re-requested | no-op (never restarts) |
| Different track, soft request | **deferred** into `NextMusic` |
| Force (`playit=TRUE`), different track | replaces immediately |
| Force, same track already playing | no-op |
| `StopLastMusic` set (call right after a force) | next soft request plays now, not deferred |

## The deferred-switch queue

A soft request for a *different* track does not cut the current one; it parks the
request in `NextMusic` with a `now + TEST_MUSIC_TEMPO` (2 s) deadline. The purpose
is to ride out a quick pass-through of an area instead of chopping its music.

`CheckNextMusic()` (called every frame from `PERSO.CPP`) drains it:

```
if NextMusic != -1 AND now > NextMusicTimer AND !IsStreamPlaying():
    PlayMusic(NextMusic, FALSE)   // current track has ended -> start the queued one (soft)
```

The switch waits for two things: the 2 s debounce window *and* the current track
finishing. This is retail parity (#406): scene music plays the current track out
and only then moves to the next, instead of hard-cutting. `IsStreamPlaying()`
reports EOF (and detaches the spent stream), so by the time the drain runs there is
silence to play into.

The drain is **soft** (`playit = FALSE`), and that matters. Because the gate has
already established the current stream ended (`GetMusic()` is 0), the soft path plays
the queued track immediately rather than re-deferring, so it still takes over. The
point of `FALSE` is that it leaves `StopLastMusic` clear, marking the queued track as
an ordinary cube jingle. `ChangeCube()` does `if (StopLastMusic) StopMusic()`, so a
forced (`TRUE`) drain would get the queued jingle hard-stopped almost immediately on
the next area change, and the "play out, then switch" behaviour would only ever work
for the first hop. Soft keeps the chain going across areas.

This supersedes #355, which forced the switch the moment the window elapsed and so
cut the current track off. It forced because a soft `PlayMusic(FALSE)` re-deferred
forever: for the jingle layout `GetMusic()` reads `StreamName()`, which is never
cleared at natural EOF (`IsCDPlaying()` short-circuits on `cdPlaying == 0`, so
`IsStreamPlaying()` -- the call that tears a finished stream down -- never runs), so
a finished jingle looked like it was still playing. Gating `CheckNextMusic` on
`IsStreamPlaying()` reads the real playback state, which removes the reason to force:
the queued track still takes over (the #355 intent) without chopping the current one
(the #406 intent), and stays soft so the chain survives the next `ChangeCube`.

**Consequence: the new track starts when the current one ends** (plus up to the 2 s
window). On a cube change the old jingle plays out; the new one is queued and takes
over once the stream reaches EOF. Lever if you want a hard cut instead: make the
cube-entry call in `PERSO.CPP` force (`PlayMusic(CubeJingle, TRUE)`), which bypasses
the queue -- the same path cutscenes, FMVs, and chapter transitions already take.

## GetMusic, StopMusic, fades

- `GetMusic()` reports what is playing: `IsCDPlaying()` (returns the track + it
  is offset by `FirstCDTrack`), otherwise `GetNumJingle(StreamName())`, otherwise
  `0`. The decision above depends on this round-trip being correct.
- `StopMusic()` = `StopCD` + `StopStream`.
- `FadeOutVolumeMusic` / `FadeInVolumeMusic` ramp the jingle (and CD) volume over
  `FADE_MUSIC_TIME` timer units by spinning the virtual clock (`ManageTime`),
  driving to 0 / back to target. Volume flows through the `SetVolumeJingle(v)`
  macro = `ChangeVolumeStream(RegleTrois(0, MasterVolume, 127, v))`, so
  `MasterVolume` scales everything. See AUDIO.md for the fade asymmetry note.

## Pause and resume: two layers

Pause/resume is a reversible pair and **must never `StopMusic`** first: a Stop is
destructive on the SDL stream (it tears the device stream down), so a resume would
have nothing to unpause. This is the resume-silence regression AUDIO.md records.

There are two independent pause layers, both driving the one stream device:

1. **Logical** `PauseStream` / `ResumeStream` (the game's `PauseMusic` /
   `ResumeMusic`, for the Options menu and dialogue). `PauseStream` parks
   `{path, frame}` so a resume can restore even if a different stream (the menu
   theme) played and tore this one down in between. `ResumeStream` then either
   fast-unpauses the still-live parked stream, or re-opens the parked file and
   seeks back (mirrors the MILES redbook `PauseCD`/`ResumeCD`).
   - The parked frame counts from the top of the track. A restored stream is
     handed only the PCM after its seek point, so `STREAM.CPP` keeps the frame
     it was opened at (`streamBaseFrame`) and adds it back; without it a second
     menu trip in one track jumped back, and a finished track came back mid-way
     (#427).
   - A track that has played out is not parked, as `PauseCD` saves nothing for a
     stopped track. Nothing detaches a spent stream once the `NextMusic` queue
     is empty (only `IsStreamPlaying()` does that), so `PauseStream` checks for
     audio left itself. Such a pause also drops any older park: an Escape whose
     menu loaded a game never resumed, and its track would otherwise come back
     at the next dialogue once the loaded scene's track had ended.
2. **Device** `SuspendStreamOutput` / `ResumeStreamOutput` (window focus loss, in
   `AMBIANCE.CPP`). A device-only pause that does **not** touch the parked
   position, and `ResumeStreamOutput` un-pauses the device only if the stream is
   not *logically* paused. That nesting invariant keeps a focus blip during a
   menu/dialogue pause from un-pausing the music.

The decision logic for both (fast-unpause vs restore-from-park vs nothing; and the
focus nesting rule) is extracted, SDL-free, into `LIB386/H/AIL/STREAM_PARK.H`
(`Stream_ShouldPark`, `Stream_PositionFrames`, `Stream_ResumeAction`,
`Stream_ShouldResumeDeviceOnFocus`).
`STREAM.CPP`'s `PauseStream`/`ResumeStream`/`ResumeStreamOutput` are thin wrappers
that call these and run the SDL side effects, so the invariants are unit-testable.

## Stream backend: one bounded producer

The game always requests `.WAV`; `PlayStreamInternal` (`STREAM.CPP`) resolves it,
trying filesystem WAV, then the `.ogg` transcode, then a mounted disc image, then
the disc's own CD audio tracks, then cue audio. Whatever it finds, the music reaches
the device the same way: `StartProducer` queues the source's first batch, and a
background producer thread feeds the rest as it plays. A track is never held whole
(it is 30 to 40 MB of PCM), so music costs the same few hundred KB in every scene.

| Source | Batches | Seek/restore |
|---|---|---|
| WAV (filesystem, image, cue) | block-aligned batches through SDL's WAV decoder | seek to the containing encoded block, decode it and discard frames before the parked position |
| OGG (`PlayOggFile`) | `stb_vorbis`, 2048 frames at a time | `stb_vorbis_seek_frame` |
| CD audio (image or per-track BINARY file) | 14 raw 2352-byte sectors at a time | sector plus byte offset within it |

The producer pushes chunks of up to 16 KiB and waits on a semaphore, for a
rate-derived time capped at 250 ms, whenever 64 KiB of source PCM is queued. A
stop interrupts the wait.

[WAV_STREAM.CPP](../LIB386/AIL/SDL/WAV_STREAM.CPP), `AILWav_Read`, wraps bounded, complete ADPCM blocks in a RIFF packet with the original format metadata, retaining SDL's exact predictor/coefficient handling, fact-chunk policy and final partial-block handling rather than introducing another decoder. Filesystem WAVs, WAVs in mounted images and cue-referenced WAVs share this source. Neither disc-image source uses the asset loader's shared seek cursor: [DISCIMG.CPP](../LIB386/SYSTEM/DISCIMG.CPP), `DiscImage_OpenIndependent` (an image WAV) and `DiscImage_OpenRawIndependent` (CD audio), opens a private image reader for the producer.

CD audio's byte order is measured once, when the track opens, from the same
sixteen windows of the whole track that `CdDa_NeedsByteSwap` samples
(`CdDa_NeedsByteSwapWindows`), so a streamed track gets the same answer as a
loaded one.

There is no decoded-PCM cache. Opening an OGG and decoding its first 16 KiB takes
about 0.5 ms on a Galaxy S22+, and seeking to mid-track about 2.5 ms, so a replayed
track does not need a 38 MB copy kept around (#797).

One consequence worth knowing:

- **EOF needs a flush.** `SDL_OpenAudioDeviceStream` opens the device at its native
  format, so SDL sits a format converter in the path. The converter holds a small
  tail of input it will not emit until told no more is coming, so
  `SDL_GetAudioStreamQueued` sticks a few bytes above 0 forever and the stream never
  reports end-of-track. The producer therefore calls `SDL_FlushAudioStream` once the
  source's whole PCM has been pushed (on a natural finish, not after a stop), which
  lets the queue drain to 0 so `IsStreamPlaying()` can report EOF. This matters
  for the deferred-switch queue (#406): the queued track waits on `IsStreamPlaying()`
  going false, so without the flush it would wait forever.

## Testing

The music state machine and stream lifecycle are host-tested. Four targets under `tests/music/`:

- **`test_music_pause_resume.cpp`** compiles the real `MUSIC.CPP` against a spy AIL
  backend (records ordered calls; a small model of "what is playing" that the test
  controls). Covers pause/resume-never-Stop (CD and jingle layouts), faded resume,
  the #406/#355 deferred switch (the queue waits for the current track to end, then
  the queued one takes over), the full decision matrix (nothing/same/different/force/
  `StopLastMusic`), `CheckNextMusic` timing and empty-queue edges, the `GetMusic`
  round-trip, and fade convergence.
- **`test_music_stream_park.cpp`** unit-tests the pure `STREAM_PARK.H` decisions:
  fast-unpause vs restore-from-park vs nothing, the focus-nesting invariant, when
  to park, the parked position after a restore, and exact rate-derived queue waits.
- **`test_music_stream_resume.cpp`** compiles the real SDL `STREAM.CPP` against a
  fake audio device (the `AILAudio_*` seam) with a virtual clock: the device plays
  only when the test advances it. Covers where a stream resumes after menu round
  trips (one, two, after the track has ended), a game loaded from the menu, bounded-producer refills, and
  the dialogue fast-unpause, on three source setups: WAV (a bounded fake source of
  patterned PCM with a known length), an OGG track with a WAV menu theme, and both
  OGG as in the Steam and GOG Classic releases. The OGG is
  `tests/music/fixtures/silence-10s.ogg`, decoded for real; the frame a restore asks
  the decoder for is read through a test hook. The byte-exact OGG check uses
  `tests/music/fixtures/chirp-3s.ogg` instead, a different rising tone on each
  channel, since silence would only prove the length. CD audio is read for real from a
  generated two-track bin+cue: byte-exact PCM in both byte orders, and a resume that
  lands mid-sector. Reversed, each kind of track is its own PCM with left and right
  exchanged, a change mid-track keeps every frame, and a mono track is untouched.
- **`test_stereo_swap.cpp`** unit-tests the pure `STEREO_SWAP.H` exchange: each
  sample size, twice over, and a buffer that ends inside a frame.

The producer tests also check reduced queue queries while paused, prompt cancellation of a full-queue wait over repeated stop/start cycles, a queue that never holds more than 64 KiB, and byte-exact PCM across a complete WAV, OGG and CD track.

`tests/platform/test_music_wav.cpp` compares every decoded byte against whole-file SDL decoding for PCM at several bit depths, extensible PCM, float, A-law, mu-law, MS ADPCM and IMA ADPCM. It covers mono/stereo, seeked restores, fact hints, partial blocks, deterministic randomized inputs, malformed files, bounded initial reads and image-source ownership after unmount. `test_sdl_audio_playback` uses the production transport with dummy output to pin the 64 KiB queue bound, cancellation while full, pause/focus nesting, menu restore and natural EOF. `test_disc_image` interleaves asset and independent-reader access on separate threads and checks that the private reader survives global unmount.

Why a mock rather than the real backend: the runtime control harness (`--exec`,
`--tick`) cannot reproduce music-state bugs, because its headless audio never
reports a stream as playing (`IsStreamPlaying()` stays 0), so `PlayMusic` always
takes the clean "nothing playing" path. The spy mock lets a test *set* "track X is
playing" and assert what the state machine does. Grow these files scenario by
scenario as behaviour is pinned down.

## Debugging on a live game

- `audio global log 1` (console) turns on the `[MUSIC]`/`[CD]` trace channel, including WAV prefill bytes and setup time in milliseconds.
- `cube <N>` jumps to a scene, which runs the cube-entry music path.
- `playmusic <num> 1` starts a track by number. On the US CD, 5 is CD track 6,
  the shortest at 54 s, which makes it the quickest way to reach end-of-track.
- With a `-DLBA2_CONTROL_SERVER=ON` build and `--listen`, `key esc` reaches the
  main menu too, so a menu round trip can be driven from outside (Esc to the
  menu, Esc again to resume) and read back from the `PauseStream park=` and
  `ResumeStream restore` lines.
- Traces land in `adeline.log` and on stderr (the terminal sink emits plain,
  tagged lines even when redirected), so grep the file or read stderr; logs never
  go to `stdout`. (These `[MUSIC]`/`[CD]` lines are INFO, so the toggle alone
  surfaces them; a `--log-level warn` run would suppress them.)

See AUDIO.md for the full logging reference and `audio global status`.
