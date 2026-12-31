# The recorder as an observer: architecture review

An architecture review of the session recorder against what it is for: an oracle a refactor can be
checked against, a bug report a player can attach, a fixture that carries its own assertion, and a
session a player can replay themselves. Judged on three properties those uses need -- minimal impact
on the session observed, telemetry good enough to explain a failure, and a file that travels. It
proposes an ordering and commits nothing.

Pinned to `c00a0406`, which was `origin/main` when it was written. Merged work since then is cited
by number and SHA wherever it bears on a conclusion, and the count is deliberately not stated, since
a number in this position is the first thing here to go stale. **#621** (`5de09158`) put the telemetry cost figures into
[RECORDING.md](../RECORDING.md), so they are cited from a file rather than a session. **#622**
(`4aaf7bd1`) taught `dump_recording.py` to read telemetry, clock and analog offline. **#624**
(`eb786441`) is discussed below as the clearest example of the fix shape this review recommends. **#625**
(`32a8db9f`) closed two of this document's own sequencing items while it was being written; they are
struck through rather than deleted, so the ordering argument stays readable. **#626** (`79981ad5`)
taught the offline reader to name digest version 2. **#623** (`c7617da8`) closed the
`--verbose` double duty discussed below. Later still, **#630** consolidated the clock pacing,
**#635** and **#636** (`8b34304c`) closed the loose-clock fade wedge, **#637** (`952e77b3`) and
**#638** (`51fe3890`) closed the reproduction-rate causes named in the sequencing, **#641**
(`01ccb118`) measured the modal clock waits and priced step A, **#643** (`04da39cc`) gave a wedged
replay a verdict, **#644** (`8459d94b`) closed item 12, **#646** (`f9bca648`) and **#649** (`861e1201`) closed and
then repaired the input channel this document opens on, and **#650** (`a2affb54`) gave every hashed
field a declared membership class. Open work is
named with its number and state where it changes a conclusion; nothing here depends on any of it
landing.

Line numbers were read from the working tree at that commit, **except where a citation is to code
that did not exist then** -- the pacing funnel (#630), the replay verdict line (#643) and the
membership classes (#650) are all later than the pin, and a passage citing them says so and reads
its numbers at `270d9cba`. Mixing two bases silently is the failure this note exists to prevent: a
line number is only worth having if someone else can land on the same line, which means knowing
which tree to open. Measurements marked *(measured elsewhere)* were made by another session and are
cited rather than re-derived; where such a measurement is against a later tree than the pin, the
passage says which. Everything asserted about the source was read here. A set of figures that circulated
during this review has since been withdrawn and is listed at the end, so nobody re-derives them.

## Why the recorder exists

Worth restating, because two of the frictions below are the price of a use nobody is currently
optimising for, and one of them is the price of a use that has not arrived yet.

**It is the oracle a refactor has never had.** A pure refactor is one that leaves the simulation
identical. A corpus of recordings replayed against a new build says exactly that, per tick, by
field name. [ARCHITECTURE_GLOBALS.md](../ARCHITECTURE_GLOBALS.md)'s bounded-context work is
precisely the change that should be invisible to every recording, and until the recorder existed
there was no way to say so except by argument. This is the use that pays for the format work, and
it is the one that wants the digest to be *complete* more than it wants the recorder to be
comfortable.

**It is a bug report a player can attach.** One file, self-describing, that says at a named tick
when it did not reproduce on the maintainer's machine rather than looking like it did. This use
wants portability and honesty, and it is the one that makes a plausible wrong answer the worst
failure mode there is.

**It is a fixture that carries its own assertion.** 62 control-harness fixtures are a script plus a
separately-maintained expectation. A recording is the same thing recorded, and the expectation
cannot drift from the script because it is the same file.

**And the bonus: a player can replay their own session.** This is the one that turns every design
choice above into a constraint. It has to work with no flags and no paths, from where the player
already is, on the machine and the config they already have, and it has to give the session back
afterwards. `rec start` / `rec stop` / `rec play` is the right shape for it, and the mid-session
path is genuinely reachable today.

## The finding

**The recorder is three things wearing one name, and only the first can be passive.**

| Role | What it does | Can it be passive? |
|---|---|---|
| Observer | Samples the poll at `UpdateKeyboardState`, digests state per tick, writes the file | Yes, and it nearly is |
| Scheduler | Pins the simulation step, then paces frames with `SDL_Delay` to undo the pinning | No, by construction |
| Session manager | Writes a snapshot, reloads it, holds a return point, swaps the binding tables | No, by construction |

The observer half is well built. Four hooks, three of them weak symbols so `LIB386` carries no
dependency on `SOURCES` ([KEYBOARD.CPP:60](../../LIB386/SYSTEM/KEYBOARD.CPP#L60),
[TIMER.CPP:269](../../LIB386/SYSTEM/TIMER.CPP#L269),
[CONSOLE.CPP:1617](../../SOURCES/CONSOLE/CONSOLE.CPP#L1617)), one function wide at the digital
waist, a single self-framing file, and a numeric contract in the header. That is a good design and
this review does not propose changing it.

The other two roles are borrowed, and **every friction on the list below is one of them showing**.
The recorder took them because the engine has no simulation tick and no notion of a resumable
simulation state. It is not that the recorder reached too far; there was nothing there to hold on
to.

The practical consequence: **stop trying to make the recorder passive by improving the recorder.**
Name each borrowed responsibility and give them back one at a time. One of the three is already half-returned, and the
measurement behind it says the trade the recorder was built on may not have been necessary.

## Where the seams are

Every system this review touches, and where the recorder reaches into each.

```
   console verb                                      player keys / pad / mouse
        |                                                        |
        v                                                        v
+-------------------+                                +-----------------------+
|  CONSOLE          |                                |  INPUT                |
|  Console_Execute  |                                |  MyGetInput           |
|  verbs, overlay   |                                |  TabKeys . Key . pad  |
+---------+---------+                                +-----------+-----------+
          | Record_CommandHook                                   | Record_PollHook
          v                                                      v
 +=======================================================================+
 |                      RECORDER   (SOURCES/RECORD.CPP)                  |
 |         poll . clock . tick . command . wait  hooks                   |
 |         observer  +  scheduler  +  session manager                    |
 +===+===================+========================+===========+==========+
     |                   |                        |           |
     v                   v                        v           v
 .rec file          CLOCK (TIMER)          DIGEST (CONTROL)  savegame
                                                             (SAVEGAME)

                +--------------------------------------+
 tick advance --|                                      |
extra present --|   FixedDtStep()   one mint point     |--> TimerRefHR
non-present ----|   four policies, one funnel          |
overlay --------|                                      |
                +--------------------------------------+
                        ^                    ^
                        |                    |
              +---------+--------+  +--------+----------+
              |  PRESENT         |  |  MODAL LOOPS      |
              |  BoxUpdate/Blit  |  |  INVENT GAMEMENU  |
              |  a present IS a  |  |  AMBIANCE MESSAGE |
              |  tick            |  |  HOLOPLAN CONFIG  |
              +---------+--------+  +-------------------+
                        |
              +---------+--------------------------------+
              |  MainLoop (PERSO)   one iteration =      |
              |  one tick = one digest                   |
              +------------------------------------------+

  ChangeCube (OBJECT) --> Rnd_Seed(TimerRefHR) --> RNG, one shared stream
                      \-> CameraCenter (INTEXT) x2 --> camera state
  LoadGame (SAVEGAME) --> restores clock and world
```

**Every finding in this document sits on an edge of that picture rather than inside a box.**

| Finding | The seam it sits on | State |
|---|---|---|
| The boot `ChangeCube` seed | save/load and the RNG, through the clock | #637 |
| A first-poll delta assigned over | the recorder and the clock | #638 |
| The loose-clock fade wedge | the recorder's held clock and the wait loops | #635, #636 |
| The console double-clock | the console, the present and the clock | closed, as a fourth policy |
| Presents-never-mint deadlocks | the modal loops and the clock | #641 merged |
| Two `GereArdoise` waits with no pump | the modal loops and the clock | #641 merged |
| A command replayed a tick early | the console, the recorder and the main loop | #644 merged |
| The save-name stall | input and the recorder, on a channel outside the tap | #646, repaired by #649 |
| The device fact that gates it | the format and what it declares | to be carried |
| The camera at tick 0 | save/load, the settings and what the camera remembers across a load | #642, carried as `state.camera` |
| Digest membership | the digest and what a load restores | #650 merged, #652 open |
| Three outcomes, two strings | the recorder and its own verdict | #643 merged |

Not one of them is a module wrong on its own terms. Each is two systems disagreeing about a shared
assumption at the line between them, and three assumptions account for most of the list: **a present
is a tick**, **the clock is the only thing a loop waits on**, and **input is whatever the polled
tables hold**. Each is a label on an arrow above, which is why the borrowed roles show up here and
not inside the recorder.

## The failure mode is plausible wrong answers

Four measured findings this review was nearly built on were artefacts. Before PR #616, a replay with
no game to replay into did not refuse: it diverged, reported a tick, and nothing in its output
distinguished "the simulation diverged" from "there was no simulation to diverge from". A replay arm
that omitted `--load` produced a constant clock offset, an audio figure, an optimisation-level figure
and a cross-platform figure, and each was the missing start state wearing the costume of a result.
They are listed at the end so nobody re-derives them.

**The recorder's value is entirely in being believed, so its failure modes have to be
distinguishable from its findings.** Every other quality -- portability, low overhead, a compact
file -- is worth nothing on a tool that answers confidently when it does not know. The general form
of that, with the other instances it turned up across the engine, is in
[BUG_HUNTING.md](../BUG_HUNTING.md) under "Oracle discipline"; what follows is the part specific to
this recorder.

The rule: **a replay that cannot establish its own preconditions must refuse and name the
precondition, never proceed and report a tick.** #616 closed one such case. Three more are
open or were open recently.

**The settings comparison is a reporter where it needs to be a gate.** A replay into a run whose
settings do not match still runs to completion:

```
[rec] 6 mode line(s) differ; this replay may not reproduce
[rec] consistency failure at tick 0: recorded 36767d57..., replayed 20723fe5...
[rec] replay ended at poll 901: 901 ticks checked, first hash mismatch 0, clock drift max 0 ms
```

Exit code 0, and the broken precondition was detected and named *before* the run started. Read
quickly, "first hash mismatch 0" is a simulation result; it is a settings mismatch the tool spotted
and continued past. The cause is structural: `replay_report_mode`
([RECORD.CPP:1540](../../SOURCES/RECORD.CPP#L1540)) is `static void`, so it counts differences into
a local, prints them, and returns nothing its sole caller ([:1998](../../SOURCES/RECORD.CPP#L1998))
could act on.

The scope is smaller than "decide which lines are fatal", because half is already decided.
`mode_line_ignored` ([RECORD.CPP:1511](../../SOURCES/RECORD.CPP#L1511)) is the advisory set with a
reason against each entry: the clock baseline is restored rather than matched, the binding payload
is installed rather than compared, `build.platform` differing is the whole point of a cross-platform
replay, `mode.verbose` never reaches the simulation. The fatal half is probably **`settings.*`
alone** -- those lines come from `Control_DescribeState`
([CONTROL.CPP:1847](../../SOURCES/CONTROL.CPP#L1847)) under one prefix, so the gate is a prefix test
symmetric with the ignore list, and it never reaches `build.platform`. The settings block is
simulation-affecting by construction: every member earned its place by a measured divergence.

**A replay still needs the `--load` the recording ran under.** [RECORDING.md](../RECORDING.md)
documents it, including for a mid-session recording that reloads its own snapshot, and the research
doc names making a recording self-contained as the highest-value open item. This review adds a
reason: it is the precondition whose absence produced four false findings in one afternoon. Until it
closes, the refusal is the safety rail, and the refusal is newer than most of the recordings in the
tree.

**A truncated run reads like a passing one.** A 90,692-tick contributed recording, replayed without
its preconditions met, stopped at recorded tick 36 and exited cleanly with no `replay ended` line at
all. That is [RECORDING.md](../RECORDING.md)'s documented limit firing on a real file. The session
that hit it was careful enough not to report 36-of-90,692 as a divergence; the next person will not
be. A replay that ends without printing its summary should say why.

**And the report caps mean a divergence can only ever name 24 values** -- 3 keyframes
([RECORD.CPP:2527](../../SOURCES/RECORD.CPP#L2527)), 3 telemetry ticks (:2561), 8 fields shown
(:2582). A broad divergence and one stale flag produce reports that read alike, and telling those
apart is the whole job on the day something real diverges. Keep the console cap; lift it on the
file. That is sequencing item 4, and it is currently blocking a feature rather than merely annoying.

### What a verdict is worth, and what to repeat

Both ends of a loose recording move, and they were established one at a time in a way worth reading
as a caution about K.

A first measurement found that any single loose recording replays to the same verdict every time --
one file clean 10/10, one mismatching at tick 1 10/10, one at tick 235 10/10 -- while two recordings
from an identical command line differ. That supports "it is the recording that varies, not the
replay", and it is wrong as a general claim. A wider design retired it: **K=8 fresh recordings, each
replayed twice, found the two replays disagreeing on 2 of 8 files in one arm and 3 of 8 in another**
*(measured elsewhere)*. Replays do disagree, on roughly a third of files. The first result was three
files that happened to be stable, which is what a small K looks like when it is lying.

So a loose corpus needs **both**: K fresh recordings, and each replayed more than once before
acceptance. Recording once and replaying once measures neither variable; recording once and
replaying K times measures the weaker one.

**Both variables were already written down, in one sentence, and every reader took half.**
[RECORDING.md](../RECORDING.md) records that the ambience fix took "one recording replayed five
times ... from clean on some runs and diverging on others to clean on all five, and a sweep of eight
fresh record-and-replay pairs ... from none clean to three." First clause replay-side, second clause
per-recording, and separate readers cited each without noticing the other. The tidy reading -- that
the first clause describes a defect since fixed -- is also wrong, and contradicted by the
disagreement column above. What it establishes is that the fix helped *that one recording*, at n=5.
A single clean result establishes *can*, never *how often*.

### The rate has a named cause, and it is not per-frame state

Everything `--fixed-dt` has been found to mask until now was frame-timing state: the sub-step carry,
the hero's animation anchor, the audio gate. The reproduction rate has a different cause, and it is
a single line.

`ChangeCube` reseeds the engine's one RNG stream from the game clock:
`Rnd_Seed(Demo_RngSeed(DemoSlide, TimerRefHR, NewCube))`
([OBJECT.CPP:1194](../../SOURCES/OBJECT.CPP#L1194)), and `Demo_RngSeed`
([DEMO_SEED.CPP:7](../../SOURCES/DEMO_SEED.CPP#L7)) returns the cube number under `DemoSlide` and
**`TimerRefHR` otherwise**. On a boot `--load` the cube change runs before the savegame's clock
lands, so the seed is the process's own boot duration in milliseconds. Measured across replays of one
byte-identical file: seeds of 44, 48, 49, 50, 52, 54, 58, 63, 70 and 75 *(measured elsewhere)*.

Three things follow, all from the same instrument:

- **The seed decides the verdict, deterministically.** 16 replays of one file under load, seed and
  verdict read from the same run: seed 44 gives a mismatch at tick 159, seed 48 replays clean, seed
  49 mismatches at tick 5, each three times out of three. No seed produced two verdicts.
- **The rate is boot jitter.** One fixed recording, N=24 a side: 1 of 24 diverged idle, 14 of 24
  with six spinners on six cores.
- **`--fixed-dt` pins the seed to zero**, because `Timer_EnableFixedDt` zeroes `TimerRefHR`. That is
  why a pinned replay is exact, and why this appeared in no pinned measurement.

The mechanism was already written down. [plan/RECORDING_RESEARCH.md](RECORDING_RESEARCH.md) records
that `ChangeCube` "is the engine's only `srand` and seeds from `TimerRefHR` outside the demo reel,
which is what makes a cube change anywhere in a session clock-sensitive". What had not been
connected is that this *is* the reproduction rate rather than one contributor among several. A fact
being documented is not the same as it being read, and this is the largest instance of it here.

**And the RNG stream is in none of the three categories above**, which is what let it sit unnoticed:
`rng.draws` is deliberately reported rather than hashed, the seed is carried nowhere, and no
savegame restores either. The membership rule would have raised it as a question the first time
anyone applied it.

The fix shape exists in the tree for the sibling case. `SOURCES/RECORD.CPP` says of the mid-session
path that two ends reaching the cube change at different readings draw different streams, and that
pinning the clock before the load settles it at its cause. The boot `--record` and `--replay` path
has no equivalent, and one constraint rules out the obvious version of it: **a replay cannot ask the
file for the seed at the moment the seed is used.** The recorder arms on its first input poll, which
is after the boot load, and by then the stream is seeded and drawn from. No later correction reaches
it, so the one field has to be read where the flag is parsed, ahead of the load.

That is the shape #637 took (`952e77b3`). The header carries `clock.rng_seed`, `--replay` peeks that single
field at arm time while everything else still waits for the recording to be opened properly, and a
seed hook hands it to `ChangeCube` for the first load only; every later cube change seeds from the
clock the savegame restored, which both ends already agree on. Additive, so a file without the field
replays exactly as before.

The mechanism was re-derived from the source independently rather than taken from here, and
instrumented at the seed site: 14 replays of one byte-identical file, seed 40 -- the recording's own
-- clean 11 times of 11, seed 41 diverging at tick 225 three times of three, no seed giving two
answers. Twelve fresh recordings replayed twice each move the reproduced column from 4 of 12 to 10
of 12, and **the disagreement column from 5 of 12 to zero**, Fisher two-sided p = 0.036 and 0.037
*(measured elsewhere)*. The disagreement column is the stronger of the two, and it is the one to
watch on any measurement of this kind: a replay takes its input, its clock, its step and its
bindings from the file, so two replays of one fixed file disagreeing says it is reading something
the file does not carry. That is a bounded search rather than an open one.

### What is left of the rate is a delta the replay throws away

With the seed carried, 1 recording of 16 still fails, the same file giving the same verdict twice.
The digest names `obj[1].LastTimer`, `obj[1].NextTimer` and `sim.carry` -- an actor's animation
anchors and the sub-step carry, all **one millisecond apart**, which is one animation sub-step on
the first actor stamped *(measured elsewhere)*. So the residual is a real divergence rather than a
digest reading state nothing carries, and the field names are what settled which: none of the five
globals named below appears in it.

The cause is on the reading side. A recording banks the interval between the reading `record_begin`
takes its baseline from and the reading the first `record_poll` holds, and writes that down as the
first poll's delta. The replay adds that delta to `s_replaySrc`
([RECORD.CPP:1947](../../SOURCES/RECORD.CPP#L1947)) and then calls `SetTimerHR` with the baseline
five lines later, which assigns straight over it. The two ends part by exactly that interval, and
the interval is only ever non-zero while the clock is live. Installing the baseline before the
advance, so the replay banks the same first interval the recording did, is #638 (`51fe3890`).

**Two hypotheses died on the way, and why each was reached transfers further than the answer
does.** The first is that the header's declared baseline is stale
relative to the recording's own first tick, which is the natural reading of a failing file whose
header sits a millisecond under the digest that failed. It came from comparing the header against
`sim.carry`, which is a different field, and a trace over 20 runs killed it -- the
header value and the recording's own tick-1 `TimerRefHR` are equal every time, on clean and failing
files alike *(measured elsewhere)*. The second is that this was a digest-membership defect, killed
by the field names above.

Both wrong readings put the fault in the writer, and one line explains why. `record_begin` carries
a comment describing this exact failure ([RECORD.CPP:1146](../../SOURCES/RECORD.CPP#L1146))
-- the baseline "has to be the clock the first recorded frame runs on, not the one the frame arrived
with" -- and that comment is correct, closed, and about the other end. **A comment that names the
failure mode you are chasing is a magnet.** It reads as a confession and is more often a record of
someone having already handled that side.

**The clock-live shape holds even though the cause moved.** The seed is a constant substituted for a
variable, since `Timer_EnableFixedDt` zeroes `TimerRefHR` and every pinned run therefore seeds with
0; this is an interval that only accrues while time passes between two samples. Neither is per-frame
state and neither can appear in a pinned measurement, which is the whole of why they went unfound
for as long as they did. The list of what `--fixed-dt` masks is not a list of per-frame timing
state. It is a list of everything that is a race only when the clock is live.

**The before/after could not be measured as a rate, and forcing the precondition is what made it
readable.** A straight comparison at K=25 gave 1 failure against 1, because the fault needs the
first poll to land about a millisecond late and that happens on roughly one recording in twenty.
Holding the first poll three milliseconds back, under a temporary env gate, turns the same number of
runs into a conditional: **15 of 15 failed before, 1 of 14 after** *(measured elsewhere)*. The
general form of that move is in [BUG_HUNTING.md](../BUG_HUNTING.md); the recorder-specific point is
that the natural rate then follows from how often the precondition holds and needs no large K at
all.

**A second unaccounted interval remains**, in that 1 of 14 and with the same millisecond-wide
signature. Recorded, not chased.

## The perturbation ledger

Everything the recorder changes about a live session, read at `c00a0406`. This is the list a
"minimal impact" claim has to be made against, and no doc currently holds it in one place.

| # | What | Where | Path |
|---|---|---|---|
| 1 | Pins the simulation step to 16 ms and zeroes `TimerRefHR` | [RECORD.CPP:1061](../../SOURCES/RECORD.CPP#L1061) | `rec start` |
| 2 | Paces frames with `SDL_Delay` to the tick boundary | [RECORD.CPP:2339](../../SOURCES/RECORD.CPP#L2339) | while pinned |
| 3 | Latches one clock reading per frame, so every `ManageTime` in the frame reads the poll's sample | [RECORD.CPP:2292](../../SOURCES/RECORD.CPP#L2292) | loose clock only |
| 4 | Writes a savegame and reloads the scene, mid-session | `record_reload_issue` | `rec start` |
| 5 | Marshals and flushes the tick record on the game thread | [RECORD.CPP:2397](../../SOURCES/RECORD.CPP#L2397) | always, while recording |
| 6 | Swaps `DefKeys` / `GamepadKeys` for the session's duration | `bindings_install` | replay only |

Which path a player is on is easy to get backwards. **A mid-session `rec start` always pins the
step itself** -- `record_reload_issue` arms
`Timer_EnableFixedDt` at 16 ms whenever the run did not already ask for one, and the comment there
explains why that is the only safe place: the call zeroes `TimerRefHR` and the load that follows
puts the clock back. So a player recording from the console is always on the paced path. The loose
path is `--record` from the CLI on a run that did not pass `--fixed-dt`, which is a developer path
and already warns at the moment of recording ([RECORD.CPP:1199](../../SOURCES/RECORD.CPP#L1199)).

Items 1 and 2 are what a player feels, and they are worth reading together: **2 exists to undo 1.**
Pinning the step makes game time advance per present rather than per wall clock, which measured
3.49x real time headless with no recording running at all, so the recorder inserts sleeps to put
real time back. A scheduler compensating for its own scheduler. The four rows under "Assert the
rate, not the state" below are the measurement, and they say something the ledger alone does not:
the pin is the perturbation, the observer is free, and the pacer succeeds on the main loop and does
not reach the modal loops. A playtest list *(measured elsewhere, from EPmager)* -- 60 fps lock,
transitions and menus racing, dialogue skipped -- is the "minimal impact on gameplay" principle
failing in the configuration a player actually records in, and its three symptoms are exactly the
places a modal presents without ticking.

**And the pacer is a ceiling with no floor, which is the half of item 2 the rate measurements above
cannot see.** (This passage cites the pacing funnel #630 brought in, so its line numbers are read at
`270d9cba` rather than at the pin.) They were taken headless, where the game outruns real time and the only question is
whether the pacer holds it back. A player is on the other side of that line. `FixedDtStep` mints one
dt and then calls `Timer_SleepUntil(PaceAnchor + PaceSteps * FixedDt)`
([TIMER.CPP:184](../../LIB386/SYSTEM/TIMER.CPP#L184)), and `Timer_SleepUntil`
([TIMER.CPP:160](../../LIB386/SYSTEM/TIMER.CPP#L160)) sleeps only `if (ahead > 0)`. Nothing anywhere
mints a second step to make up a step that arrived late, and that is a decision rather than an
omission -- the `PACE_GIVEUP_MS` branch says so: *"Give the time up rather than sprint to win it
back, which would run the game fast to make up for having run it slow."*

So under a pinned step **game time is frame count times dt**, and the pacer bounds it above at 1.0x
and not at all below. At `--fixed-dt 16` the break-even is 62.5 fps: render faster and the pacer
sleeps the difference away, render slower and the game runs slow by exactly the shortfall.

Measured on a real player session *(measured elsewhere)*: 3,083 ticks at 16 ms is 49.3 s of game
time, against 85.5 s of wall time from the file's own timestamps. **0.577x, averaging 36.1 fps**, and
the two are one reading stated twice rather than two agreeing measurements. Outside a single 272 ms
window the pacer never had to throttle at all. The player's report of it was "exterior is slow,
interior is faster than usual", which is frame rate and not scenes: the exterior renders further
under 62.5 fps than the interior does.

**Three mechanisms are in play and the repair differs by which one is named**, so they are worth
keeping apart. The **pinned step** is what couples game time to frame count, and `--fixed-dt` is a
flag the *player* supplies; the recorder only warns when it is missing
([RECORD.CPP:1435](../../SOURCES/RECORD.CPP#L1435)). The **pacer** is what the recorder itself
installs, four lines below that warning ([RECORD.CPP:1442](../../SOURCES/RECORD.CPP#L1442)), and it
removed the fast half and never touched the slow half. The **missing simulation tick** is why pinning
has to mean one step per rendered frame in the first place. A reader who takes this as an argument
against the pacer gets a session that is worse in both directions.

Which makes this the interesting number in the whole ledger: **the first measurement of what the
missing simulation tick costs a player rather than a fixture.** Everything else pricing the tick
ladder prices it against tests. And it is the review's own finding turned around -- the recorder
borrowed the scheduler role because there was no simulation tick to borrow it from, and this is the
bill for that arriving at the person holding the controller. What the recorder warns about is the
replay it will not get without the flag; what it says about what the flag costs is nothing.

Item 3 is the subtler one and the one to read twice. On the loose path the recorder replaces the
value the engine's own clock function returns, at roughly a hundred call sites, for the duration of
the recording. The comment at the site defends it as touching no mode flag, which is true and is
not the same claim as leaving behaviour unchanged. It also carries an explicit carve-out for
`FadeToPalAndSamples`, which is the shape of a hook that has to know about its host.

Item 5 is measured and fine, and the measurement is more interesting than the verdict. On the loose
path with no pacer, the extra cost of writing per-tick telemetry is 0.100 ms a tick *(measured
elsewhere: same three source files swapped against their own parent, CPU time, two tick counts per
binary to isolate 600 ticks, three reps, medians)* -- 0.6% of a 16 ms budget, and on the paced path
it is inside slack the pacer was going to sleep through anyway. Headless it reads as 9% more CPU
per tick, which is worst case by construction, since a headless tick is 1.07 ms with nothing
rendering. Two things worth keeping from it:

- **The cost is user time, not sys time.** The `write` and the per-tick `fflush` are absorbed by the
  page cache; the 0.1 ms is the marshalling loop of 578 `put32` calls. So anyone who wants this
  cheaper should look at the encoding, not the I/O.
- **The caveat travels with it.** Linux, warm page cache, local SSD. A slow or full disk, or a user
  directory on a network mount, could make the flush cost real in a way CPU time cannot see. The
  honest cost of the change is 2.1 MB per 900 ticks; the 0.1 ms is not the part to worry about.

### The invariant has no test, and the obvious test does not work

The research doc states the passivity requirement well -- "a recorder that perturbs the run it
observes produces recordings of a game nobody played" -- and describes the A/B that settles it: the
same scripted session with and without the recorder, state diffed. There is no such arm in
`tests/automation/test_record_replay.sh`. The nearest thing, at line 546, is a control run for a
different claim, that the recorded session moved at all.

An A/B written today would pass vacuously. Every record arm in that fixture passes `--fixed-dt 16`,
and under a pinned step `Record_ClockHook` returns before reading its latch, so the one ledger item
subtle enough to need a test is switched off in the mode the test would run in.

**And the loose-clock version of a state diff fails by construction, which is worth writing down
because it is the obvious repair and it is a trap.** Under a loose clock two runs of the same
scripted session do not reach the same state at all: game time is a function of how long each frame
actually took, so a control and a recording arm part company for reasons that have nothing to do
with recording. Such an arm would be flaky on its first day and would be "fixed" by pinning the
step, which is the exact thing it exists to rule out. The determinism the fixture currently enjoys
is itself a product of `--fixed-dt`.

**Assert the rate, not the state.** "Recording does not perturb gameplay" is a claim about speed,
and speed survives nondeterminism. Measured over 600 ticks with one `--exec-at` script, headless, and now on main in #625's commit
message rather than only in a transcript:

| Arm | Wall | Game time | Speed |
|---|---|---|---|
| control, loose | 2.73 s | 2.58 s | 0.94x real |
| record, loose | 2.76 s | 2.60 s | 0.94x real |
| control, pinned | 2.75 s | 9.58 s | **3.49x real** |
| record, pinned | 9.68 s | 9.58 s | 0.99x real |

So the arm is a ratio with a tolerance -- control against record, loose, within about 10% -- and it
is neither vacuous nor flaky. It asserts what row 2 shows, and it would have caught row 3 the day
that landed.

This is the cheapest item in this review and it is the guard that makes everything below safe to
attempt.

### What those four rows say about the ledger

They relocate the perturbation, and the third row is the one to read twice.

**The pin is the perturbation; the recorder is not.** Row 3 is `--fixed-dt 16` with no recording at
all, running the game at 3.49x real: 600 ticks are worth 9.58 s of game time where the natural run
makes them worth 2.58 s. Ledger item 1 does that on its own, before a byte is written. Row 2 says
the observer costs nothing measurable.

**The pacer works, and it covers ticks rather than presents.** Row 4 comes back to 0.99x, so
`SDL_Delay` does its job on the main loop. That has a consequence nobody had drawn: the reported
player symptoms cannot be main-loop pacing. The clock's advance points are *presents* --
`Timer_FixedDtPresent` in `BoxBlit` steps +dt for every present past a tick's first -- and the pacer
runs from the tick hook, which a modal inner loop never reaches. Fades, menus and dialogue are
exactly the places that present without ticking. So **the pacer covers ticks and not fades, menus or
dialogue**, and that gap predicts the three symptoms on the playtest list precisely.

State it as a mechanism, not a repro. It is real in the code and it has not been measured in a real
session, and one piece of evidence cuts against the simplest version of it: a 12,744-tick player
recording shows 16.5 ms a tick, so game time is not globally inflated. Whatever the modal gap costs,
it is not a uniform speed-up. This headless walking scene has no modals, which is why the suite has
never seen it either -- and is the argument for a fixture that opens one.

### The repair mechanism is itself a perturbation, and its precondition is unstated

The wait hook exists because a loop that waits on the clock without polling gets no fresh reading,
so the recorder mints one for it. That is a repair, and it is the seventh entry the ledger above
should have: **in a loop that does poll, the same repair does harm.** The reading is already fresh,
the mint lands on top of it, and the recorder then sleeps out the real time for a step it invented.

Measured on one pre-existing loose recording that crosses `ShowLogo`, 534,570 polls over 258 ticks:
it replays clean in 8 seconds, and with the hook reached from polling waits it had not printed its
first progress line after 60 seconds. That line prints every 20,000 polls, so fewer than 20,000
against 534,570 *(measured elsewhere)*. Not a subtle desync; an existing recording becomes
unreplayable, and it surfaces as a replay that appears to hang, naming nothing about the recorder.

**The precondition is real and lives nowhere in the code.** `Record_WaitHook` is reached from exactly
one place, `Timer_FixedDtPump`, and the pump reads as "call this in a wait loop". *This loop takes no
input poll* is in neither the name nor the signature, only in the reasoning of a comment, so any
later pump call in a polling loop reintroduces this silently. Splitting the pump into a
minting-only form for waits that poll and a hook-driving form for waits that do not puts the
precondition in the name, which is the only place it survives being read quickly.

For a document about minimal impact on the session observed, this is the sharpest case available:
**the observer's own repair mechanism perturbed the session harder than the fault it repaired.**

### An overlay claim outlives a re-arm

`Timer_EnableFixedDt` clears `FixedDtActive`, `FixedDtTicking` and `FixedDtSkipPresent` and leaves
`FixedDtOverlayPresent` alone, while `Timer_DisableFixedDt`
([TIMER.CPP:111](../../LIB386/SYSTEM/TIMER.CPP#L111)) clears all four. So an overlay claimed and
never presented survives a re-arm and swallows the step of the first present after it: a tick of
simulation time that does not happen and that nothing reports. The reachable route is a mid-session
`rec start` with the console open, the console being the only caller that sets the flag.

**The asymmetry between the two functions is the tell**, and it is worth more than the bug: the
disable path already knew the flag needed clearing. This flag is also examined from the other end
in this document and found safe there -- the console's own path always consumes it, because
`BoxUpdate` calls `BoxBlit` unconditionally and the hook is `BoxBlit`'s first statement.
That is a sound claim about one path and it is not a claim about the flag, which is exactly the
distinction that let the re-arm case sit unnoticed underneath it.

## Giving the scheduler back

The recorder pins the step because a recording has to be reproducible, and the explanation this
review was written against was that a host-sampled clock cannot be -- stated in
[RECORDING.md](../RECORDING.md) as the heading "The pinned step is required, not an optimisation".

That premise is false, by measurement: a loose recording reproduces `TimerRefHR` at 0 ms drift at
every tick, in every run measured. The clock reproduces fine. What does not reproduce is per-frame
state that nothing hands over, and the worked example is the one to put in front of anyone who
doubts the framing:

> `LastSimRefHR`, the #358 sub-step carry, was a `static U32` inside `MainLoop`. It decides where a
> frame's sub-step boundaries fall. It was in no digest, no save and no recording, so a replay
> started on whatever its own boot had left there.

Under `--fixed-dt` every frame is exactly 16 ms, `Timer_PlanSimSteps` always returns 1, and the
carry never matters. So:

**`--fixed-dt` is a masking mechanism, not a determinism mechanism.** It makes every frame identical
so that every piece of frame-timing-derived state is trivially equal, which is why nobody ever had
to ask where that state lived. Believing the docs' premise sends the next person off improving
clock fidelity instead of finding the unsynchronised state.

That heading is now "The pinned step is still required, and not for the reason it looks like", which
is the correction this section argued for, landed in #625. The distinction it preserves is the one
to keep: the pinned step is still required *today*, so the warning telling a player to relaunch with
`--fixed-dt 16` remains right. What changed is why. The old heading made a claim about the world and
was false; the warning makes a claim about this build and is true. The difference that matters is
between "the host clock is unreproducible" and "there is hidden state and one flag was hiding it" --
the second names work that can be finished, and three pieces of it have been.

The rule to adopt out of that is worth more than the specific fix:

> **When the recorder wants a setter on game-world state, the savegame is not restoring enough.**
> The answer is not an accessor pair on `CONTROL`; it is to put the variable with the function that
> computes it, and then to decide whether it belongs in the save, the digest, or both.

That rule was followed on the carry -- `Timer_PlanSimSteps` lives in `TIMER.CPP`, so the carry
belongs in `TIMER.H` beside `TimerRefHR`, which `RECORD.CPP` already reads and writes -- and it cost
no accessor and no build-graph exception. (An earlier draft of this review also credited it with
taking `DEFINES.H` fan-in from 57 to 56. That was wrong, and is one of the cases collected under
"Oracle discipline" in [BUG_HUNTING.md](../BUG_HUNTING.md): the count came
from a tree configured without `LBA2_BUILD_TESTS` and so was a translation unit short. On main
`DEFINES_FANIN` is 57 both before and after.) That is the shape
to repeat, and it scales: each such variable found is one less thing `--fixed-dt` has to mask, and
the day the list is empty, items 1 and 2 leave the ledger together.

**One known exception, so the rule is not read as covering everything -- and it has since been
closed.** The hero's animation anchor was stamped by `InitAnim` during boot, *before any tick existed
to own it*, and the load then moved the clock without moving the anchor. That was a load-path
ordering bug in its own right rather than a symptom of the missing tick, so it would have survived
the engine-tick work rather than being absorbed by it. `LoadGame` now puts the hero on the restored
clock, merged as part of #625 (`32a8db9f`). It is kept here as the worked example rather than
deleted, because the shape recurs and is worth recognising on sight: state stamped before a load,
from a clock the load then moves. The fix that survives is re-anchoring dependent state where the load restores
the clock, which is what `Timer_PlanSimSteps` already does on a game-clock rewind for the same
reason. Making the boot clock itself deterministic is the option to avoid: `TimerRefHR` at boot
feeds `Rnd_Seed` at `ChangeCube` on the fresh-start path, so it would change normal play, and the
engine-tick work would want to redo it properly afterwards.

## The digest needs a stated membership rule

The best design finding of this review, and it is not mine.

`Control_StateDigest` mixes five globals that no savegame carries: `NumObjDial`, `GameChoice`,
`GameNbChoices`, `FlagFade`, `FlagBlackPal`
([CONTROL.CPP:1754-1758](../../SOURCES/CONTROL.CPP#L1754)), where the `M` macro hashes and names in
one expression, so each is a digest member and a telemetry field at once. The same five fill the
keyframe vector at :1688-1692, which is a separate consumer and not the digest.
They survive the recorder's own reload inside the recording process and start at their
`GLOBAL.CPP` initialiser in a fresh replay, so they can mismatch at tick 0 without anything having
diverged. `dial.obj` is already documented as a false positive; it is one of five, and no rule
stops a sixth being added tomorrow. This one is read out of the source rather than measured, which
is why it survived the retractions above intact.

The shape problem: the digest is supposed to answer "did the simulation reach the same state", and
its membership was chosen as *interesting things* rather than *state a load restores*. Those are
different sets and nothing enforces the difference.

### The camera fields are two callers of one function disagreeing

On an exterior cube a mid-session `rec start` cannot replay clean at tick 0, and the fields that
differ belong to the rule's first category rather than to none of them. `BetaCam`
([CONTROL.CPP:1722](../../SOURCES/CONTROL.CPP#L1722)) and `VueOffsetX`, `VueOffsetY`, `VueOffsetZ`
(:1727-1729) are digest members, and the savegame writes and reads all of them unconditionally in
its camera block ([SAVEGAME.CPP:1314](../../SOURCES/SAVEGAME.CPP#L1314) and
[:1973](../../SOURCES/SAVEGAME.CPP#L1973)). The save carries them, so comparing them is correct.

**The file is faithful and so is every load of it.** Printed at the save's camera read site, both
paths read the same eight values out of the same snapshot: `BetaCam` 2414, offsets 11512/170/30421.
What differs is written afterwards. A watchpoint on `VueOffsetY` names `ChangeCube`, which calls
`CameraCenter` twice with different arguments and gets different answers: the branch at
[INTEXT.CPP:389](../../SOURCES/INTEXT.CPP#L389) sets it to the hero's Y, the branch at
[:400](../../SOURCES/INTEXT.CPP#L400) sets it to the cube's start height, and the two calls sit at
[OBJECT.CPP:1346](../../SOURCES/OBJECT.CPP#L1346) and
[:1352](../../SOURCES/OBJECT.CPP#L1352) *(measured elsewhere)*. A CLI load reaches `ChangeCube` from
`Control_Begin` and the recorder's reload reaches it from `MainLoop`, so the two arrive on different
branches and end on different state from identical bytes. Filed as #642.

The control is one save on one box, build and cfg: recording at the load gives `first hash mismatch
-1` and drift 0, and recording 200 ticks in gives `tick 0 state differs: VueOffsetX 11264/11512
VueOffsetY 0/170 VueOffsetZ 30208/30421`. Replaying one windowed, with audio, at the recorded
resolution reproduces it byte for byte with every mode line matching, so it is not headless, not
audio and not the platform. It needs a save with an exterior camera, which is why the shipped tests
never see it.

**The path is bounded, which is what makes #642 actionable.** Across nine recordings, all seven
made with `FollowCamera=1` differ on a camera field at tick 0 and neither of the two with
`FollowCamera=0` differs in any field at any tick *(measured elsewhere)*. Five of the seven
converge, by keyframe 64 to 240; the other two still differ on a camera field at the last keyframe
of the session, 4992 and 3712, and those two are also the only two whose hero leaves the recorded
path, so the late difference may
be downstream of the hero being somewhere else rather than the tick-0 cause persisting. That
separation has not been made, so **five of seven converge and two are unresolved** is the honest
statement. The 7-of-7 against 0-of-2 split is unaffected by it, and a fault present on one path and
absent on the other is a much smaller thing to chase than a camera that is wrong.

**A membership defect is a comparison reading something it should not. This is one function
answering differently depending on who called it**, which is worse, and it took two corrections to
get to: first the save format, which showed the fields are carried, then the read site, which showed
both loads agree. Each correction moved the fault one layer further from the digest, and the reason
it kept moving is that a tick-0 difference in a compared field looks like a comparison problem from
every distance until someone reads the writer.

**The camera is not the only cause of that tick-0 mismatch, and the other one is the membership
rule's.** `FlagBlackPal` differs 0 against 1 at tick 0 in **seven of the nine** recordings, follow
camera or not, and it is mixed into the digest. The two exceptions are the two Linux files, which
already carry `blackpal=1` -- predicted offline from their recorded keyframes and then confirmed by
replaying all nine *(measured elsewhere)*. The two `FollowCamera=0` sessions report `first hash
mismatch 0` with no camera divergence anywhere in them: that is `FlagBlackPal` on its own
*(measured elsewhere)*. So a fix to the camera path would leave every one of those nine still
reporting a tick-0 mismatch, and anyone measuring the camera fix by that string would read no
improvement and conclude wrongly. Nine of nine is also the strongest measured instance the
membership rule has -- not an argument that the class exists, a count.

### What the contributed corpus can and cannot show

Every measurement above rests on player recordings, so what the sample is made of decides what any
sweep over it can find. Fifteen exist on one machine -- nine from Windows and six from macOS, plus a
96 MB Any% session. Three properties of that set decide what is findable in it
*(measured elsewhere)*.

- **Seven carry full telemetry and eight do not.** The rest give a keyframe every 32 ticks and
  nothing between. Which kind a file is decides whether a divergence can be attributed to a field or
  only to a tick, and it is not visible from the filename or the size. The gap between the two is
  wider than "some detail is missing": the keyframe carries **24 fields**
  ([CONTROL.CPP:1725](../../SOURCES/CONTROL.CPP#L1725), read at `270d9cba`) against a per-tick value
  set measured at 434 to 956 below, so a keyframe shows a few percent of what the digest compares.
  The corner that follows looks like a contradiction when you meet it:
  **a non-telemetry file whose hash mismatches while every keyframe field agrees is not diagnosable
  at all.** The hash says something moved, the only per-field instrument covering the rest is
  telemetry, and the file does not have it. One such case is on record *(measured elsewhere)*. So
  the corpus splits by diagnostic power and not only by size: the telemetry files can localise a
  divergence, the others can only detect one.
- **The two platforms exercise different halves of the poll record.** Every macOS file has
  `analog=0` with no analog block at all; every Windows file carries them. So a claim measured on one
  platform's files is not a claim about the format.
- **Two macOS sessions carry a console command**, which is the player-layout command case, and
  neither is among the nine that have been judged.

The nine judged files are all Windows. The six macOS ones are inventory rather than verdicts: two
have been replayed and four have never been run. **A corpus is not a sample until someone says which
part of it has been looked at**, and the difference between fifteen files existing and nine files
judged is exactly the gap that makes a coverage claim wrong without anybody lying.

**A fourth property arrived with the sixteenth file, and it is about the sessions rather than the
files.** Every recording in the corpus was made under a pinned step, because that is what the
recorder asks for, and the ledger above measures one such session at 0.577x. So the corpus is made
of sessions that did not play the way their contributors' ordinary sessions play.

That is narrower than it sounds, and the narrowing is the point. Pacing moves no step *sequence* --
[RECORDING.md](../RECORDING.md) states it directly, each site mints the same number of steps whether
or not the clock is held to real time -- so nothing about these files is invalid *as a fixture*.
What changes is the **player**: someone at 0.577x presses keys at different game-times than they
would at 1.0x, hesitates in different places, and misses inputs they would have made. So the corpus
is sound for the question "does this build reproduce that session" and unrepresentative for the
question "is this what players do".

**And one session in it does not replay at all past its first spin-loop modal** *(measured
elsewhere)*. At tick 1008 a modal spun about 30,720 polls in 272 ms of clock while retiring no tick,
one record per spin; the replay left the same modal after about 8,504 and ran out of stream at poll
9,592. The verdict is `replay ended at poll 9592: 1008 ticks checked`, on a file the engine's own
hint says holds 3,083. **The run reached a third of the session and the line does not contain the
denominator that would say so** -- `replay ended` reads identically whether it finished or stopped,
which is the same defect as the two-strings-for-three-outcomes above and in the verdict rather than
the report.

Two things that run went through are worth keeping, because both were nearly recorded as something
else. (Line numbers in this paragraph are #643's verdict code, read at `270d9cba`.) Its `first hash mismatch 0` is a divergence at tick **0**, not a clean run: `-1` is the
sentinel ([RECORD.CPP:367](../../SOURCES/RECORD.CPP#L367)) and
[RECORD.CPP:1585](../../SOURCES/RECORD.CPP#L1585) names `first hash mismatch -1` as the string a
caller greps to mean the replay reproduced. So the early stop is the run's *second* fault and the
tick-0 divergence is unexplained. And the run exits 0, which is not a new defect: the
`exit(s_hashMismatchTick < 0 ? 0 : 2)` at
[RECORD.CPP:2856](../../SOURCES/RECORD.CPP#L2856) is gated on `!Control_IsActive()`, and `--fixed-dt`
arms the harness, so under the very flag the recorder asks for that exit cannot fire.

**Why the spin count differs between the two machines is not known, and one explanation was
withdrawn** *(measured elsewhere)*. "The loop's iteration count is set by CPU speed, so no other
machine reproduces it" is the obvious reading and nothing measured supports it: the recording's
30,720 and the replay's 8,504 differ in machine, OS **and** build, so naming the CPU picks one of
three variables. Replayed three times on one machine the run ended at poll 9,592 every time, so the
count is stable where it runs. What is demonstrated is that this session does not replay past tick
1008 and that the verdict does not say so; why is open.

### The report has two strings for three outcomes, and the caps hid which one you had

Six of those recordings replay their entire session and print `first hash mismatch 0`, which is also
what a run that fell apart at the first tick prints. **Under the report's caps, all six print three
lines and exit 0.** Lifted -- the keyframe, telemetry and shown-field caps all raised behind a
temporary switch -- the six separate into four different outcomes: two clean, one where the hero
leaves the recorded path at keyframe 1376 and **ends 20,302 units away**, one leaving at 2720 with
`hero.life` two apart, one leaving at 2496 by 246 units, and one deadlock *(measured elsewhere)*.

**A 20,302-unit divergence and a clean replay produced the same output.** That is the caps argument
in one line, and it is stronger than the case item 4 makes on principle: this is not a report that
is thin, it is a report that cannot distinguish reproduction from total failure.

A large part of the difference has a measured cause rather than a mysterious one, and it is entry
conditions again. All six carry `mode.audio=1`, and `--headless` implies `--no-audio`
([CLI_ARGS.CPP:95](../../SOURCES/CLI_ARGS.CPP#L95)), so every one of those replays was run without
the audio the recording was made with. Re-run with audio on: 246 units becomes clean, and 20,302 at
keyframe 1376 becomes 176 at keyframe 4224. Three runs each, identical every time, so this is not
the audio thread's own noise *(measured elsewhere)*. One recording is unchanged to the digit under
audio, reproducible four times over, and that one is a genuine divergence rather than a mode
mismatch -- which makes it the best fixture the reproduction rate has.

The seventh wedges the replay outright, at 99% CPU after tick 64, with the stack in `MainLoop` ->
`DoLife` -> `Dial` -> `SpeakAnimation` -> `PresentFrame`: a dialogue box presenting forever. That
one prints no verdict at all -- which is what #643 (`04da39cc`) closes, by naming a replay that is
waiting for input that will never come rather than letting it hang in silence.

**Three outcomes, two strings.** A replay that diverged and stayed wrong, a replay that differed at
tick 0 and then reproduced the session, and a replay that never finished are worth distinguishing
before any of them is acted on. The fix is the same shape as the entry-condition argument: the
outcome type needs the values the outcomes actually have.

**And the first reading of these six was that all of them reproduced**, taken in good faith from
capped output and repeated in this document before it was checked. The correction came from lifting
the caps and re-running, not from doubting the files. A report that clears everything deserves the
same suspicion as one that condemns everything, and the caps are exactly the kind of instrument that
produces the first.

### A contributor wrote the finding down first, without knowing it

The strongest evidence for this is not ours. A contributor sent a 90,692-tick Windows recording of a
full Any% run and, with no sight of any of the above, hand-wrote what a replayer has to arrange
first:

> "make sure to have 3 manual save files made in advance, with the save menu cursor on the 1st one
> & the inventory cursor on the Magic Ball. Then start a new game & skip the intro FMV"

That is a list of state the recording does not carry, written from experience by someone reasoning
only about their own file. The recording confirms two of the five directly: `dial.obj=2` and
`choice=490` in the recorded keyframe against `0/0` in a fresh replay *(observed elsewhere)*. Two of
the five, at tick 0, in a contributed file.

**And it extends the finding past a two-way split, because two of those three preconditions are not
process state at all.** The save-menu and inventory cursor positions are UI position, which no
savegame restores. "3 manual save files made in advance" is the *contents of the user directory*: a
recording's reproducibility depends on which save slots exist on disk, and nothing in the format or
the header expresses that.

### The rule, in the shape the evidence asks for

So the useful question is not "does the savegame restore it". For every piece of state the
simulation reads, **one of three has to be true**:

| | Where it lives | Behaviour |
|---|---|---|
| 1 | **A load restores it** | Hashed and compared. A mismatch is a divergence |
| 2 | The file carries it separately, and the replay installs it | Hashed and compared |
| 3 | It genuinely does not reach the simulation | Recorded and reported, never compared |

**Category 1 is "a load restores it" and not "the savegame carries it", and the difference is not
pedantry.** `Island`, `CubeMode`, `NbObjets` and `NbZones` appear in no savegame and are not defects:
the cube's own data file supplies them on load ([DISKFUNC.CPP:77](../../SOURCES/DISKFUNC.CPP#L77)
onwards). Read the narrower way, four legitimate fields become findings. The test also has to be the
load and not a name search, because the save writes the hero's object as a whole struct rather than
field by field ([SAVEGAME.CPP:1729](../../SOURCES/SAVEGAME.CPP#L1729) sizes it from
`sizeof(T_OBJ_3D)`), so grepping for `Obj.Alpha` finds nothing and clears a carried field for the
wrong reason. **Both errors point the same way -- a name-grep over `SAVEGAME.CPP` is not the
instrument** -- and they point in opposite directions, one manufacturing defects and one hiding
them.

The defect is state in none of the three, and the five globals are in none of the three. So are the
cursor positions. So are the save slots on disk.

**Two more members turned up by applying the rule rather than by reading for it.** `FollowCamera` is
a configuration setting that the digest mixes and the replay never installs, so it is reported in
the mode diff and compared anyway -- a settings key wearing category 1's clothes. It appears nowhere
in `SAVEGAME.CPP` and nothing reads a `settings.` line back, so no load and no install establishes
it *(measured elsewhere)*: **it is the one field in the digest that no replay can be made to start
from.** Writing the classes down does not decide it, and it should not be decided quietly -- the
honest options are opposed. Declaring it uncompared is truthful and removes a value from the hash,
which moves the digest version; carrying it is truthful and adds a sixth header key duplicating a
`settings.` line the file already has, which leaves someone to say which of the two wins.

**And carrying it is not as cheap as the other five, because it is the only one with a file behind
it.** The five are in-memory globals, so borrowing and returning them is a process-lifetime concern
and nothing on disk knows they existed. `FollowCamera` has a configuration row
([CONFIG_FILE.CPP:101](../../SOURCES/CONFIG_FILE.CPP#L101)) and the configuration is written back on
the exit path ([BOOT_EXIT.CPP:248](../../SOURCES/BOOT_EXIT.CPP#L248)), so a replay that ends without
restoring first -- a crash, a recorded `exit`, a tick budget running out -- writes the borrowed
value into the player's own configuration and it persists into their next real game.

**Which reframes the question, and the better frame is the general one: settings a replay touches
should be ephemeral.** The precedent is in the tree and is the same one the membership rule already
borrows from -- the binding tables are installed for the session's duration and handed back on the
way out. A third option nobody has priced follows from it: rather than adding a `state.` key, make
the `settings.` line the file already carries installable and ephemeral, which answers this field
and every setting a replay is later shown to turn on. That is a piece of design work rather than a
class choice, so **this field is deferred to it deliberately rather than left undecided by
accident**. And the digest
version itself: the setter accepts any value, so a recording declaring a version this build does not
know silently hashes the version-2 set and reports a divergence, where the honest answer is a
refusal naming the version *(measured elsewhere)*. That second one is the entry-condition argument
turning up inside the digest's own plumbing, and it is the cheapest of all of these to fix.

Category 2 is not hypothetical and does not need designing: **`bindings.digest` is already it.** The
format hashes the keyboard and gamepad tables precisely because they live outside the savegame, the
replay installs them for its duration and hands the player's own back on the way out. The shape of
the fix exists and shipped; it simply was never generalised past the one case that forced it. UI
cursor position is the obvious next member and is small. Filesystem state is the awkward one and may
be answerable only as a declared precondition rather than a carried value -- but naming it in the
header is strictly better than a contributor having to discover it and write it in an email.

`FlagFade` and `FlagBlackPal` are then category 3 or category 2 depending on whether they reach the
simulation, which is a question with an answer rather than a judgement call. That is the whole point
of having the rule: a field added to category 1 that the savegame does not carry becomes a bug in
exactly one of the two, and someone has to say which.

**Asked properly, the answer is category 2, and it is not close.** The Life-script interpreter reads
`GameChoice` as a conditional ([GERELIFE.CPP:238](../../SOURCES/GERELIFE.CPP#L238), `case
LF_CHOICE`), so a stale value takes a different script branch and moves actor state. The track
interpreter reads `FlagFade` ([GERETRAK.CPP:229](../../SOURCES/GERETRAK.CPP#L229)) to decide whether
the fade runs at all, and that fade pumps the clock, so a stale value changes how many steps get
minted; `FlagBlackPal` gates the same thing at
[AMBIANCE.CPP:541](../../SOURCES/AMBIANCE.CPP#L541). And `SAVEGAME.CPP` mentions none of the five,
anywhere. So they reach the simulation and no savegame restores them: **the file has to carry them
and the replay has to install them**, on the `bindings.digest` shape.

Which retires the tempting cheap fix. Dropping them out of the hash would remove a false divergence
by removing the oracle's ability to see a real one -- a stale `GameChoice` would then take a
different branch in silence. Worth measuring as a ceiling on what membership alone can buy, worth
shipping never. **The rule earned itself here**: the same question that exposed the defect also
refused the wrong repair, and neither reading was available to anyone arguing from taste.

It also gives the refactor-oracle use what it needs, which is a category-1 set that is *complete* --
the excluded extras, projectiles and sound state named as open question 3 in the research doc become
candidates to test against a rule instead of a matter of taste.

### The rule shipped, and what building it settled

Merged as #650 (`a2affb54`), the rule becomes four declared classes -- **restored by a load**,
**carried by the file and installed by the replay**, **loose**, meaning nothing establishes it so it
is collected and never compared, and **probe**, meaning not simulation state at all. Making the
class a required argument at the point where a field is hashed is the whole mechanism: a field
cannot be added without answering the question, which is what nothing enforced before.

Three results are worth carrying past the change that produced them.

- **Splitting the report moves fields onto a new line, and that is a parsed contract.** The
  uncompared fields now print under `also differs in N field(s) the digest does not compare` rather
  than under `state differs`, so anything grepping the old heading silently stops seeing them. That
  is not hypothetical: an independent test of the change read the absence of `rng.draws` from the
  old heading as the value having changed, and reported a 311-draw difference that does not exist
  *(retracted elsewhere)*. `rng.draws` is reported and never hashed
  ([CONTROL.CPP:1854](../../SOURCES/CONTROL.CPP#L1854) uses the report-only macro), so no digest was
  ever evidence about it in either direction. **A correct fix to an output moved a field a reader
  was matching on, and the failure was silent** -- which is the parsed-output rule arriving inside
  the change that makes the output honest.
- **The class-2 repair works and costs 78 bytes once per file.** The fixture replays clean with all
  five globals still compared, and the install was validated by breaking it in both directions:
  rewriting the carried value makes tick 0 fail naming the field, and deleting one line makes the
  all-or-nothing install refuse by name *(measured elsewhere)*.
- **The cheap version helps nobody.** Dropping the five out of the hash clears the fixture and then
  changes nothing at all on real files: all nine replay to output identical to the baseline, line
  for line. So the ceiling on what membership alone can buy, on this corpus, is zero -- which is a
  stronger reason not to ship it than the argument from blinding the oracle, and it was only
  available by building it.
- **Repairing a field is not a membership change.** A field moved from wrongly-uncarried to properly
  carried was already hashed and still is, so the digest version does not move; the recording gains
  a line the older reader ignores. That distinction is what keeps a fix like this from invalidating
  every recording on disk, against an instinct that says bump.

**The first evidence from a player recording rather than a built fixture** arrived after the merge
*(measured elsewhere)*. Every file in the corpus predates the `state.` lines, so a current build
replays them with nothing installed and they show `dial.obj 4/0 blackpal 0/1` at tick 0 -- the
divergence the change exists to remove, visible on real files. A recording written by a build that
has the change carries all five lines, the replay installs them, and **no keyframe field differs at
tick 0 at all**. Everything before this was measured on a fixture built to contain the defect, which
proves the mechanism and not the relevance.

That same file keeps the honest caveat attached to it: its hash still mismatches at tick 0 while all
24 keyframe fields agree, and the file carries no telemetry, so nothing in it can say which field
moved -- the corner named under the corpus above. **That residual is not attributed here to this
change, to its absence, or to anything else**; one file with no telemetry and no control does not
support an attribution, and the way to chase it is a fresh recording of the same scene with
telemetry on. #651 is eliminated by reading rather than left open: `LastInputWasKeyboard` appears
nowhere in `CONTROL.CPP`, so it is in no digest, keyframe or telemetry field and cannot move a
tick-0 hash.

The versioning answer the prototype settles: **refuse politely upward, support every known version
downward**, validated by rewriting a file's declared digest version to one no build knows.

**And the work found two false alarms in the reporting rather than in the digest.** The report
printed uncompared fields under a `state differs` heading, so `rng.draws` -- deliberately reported
and never hashed -- has been reading as a divergence since it was added. Separately, within an hour
of there being two tables, the digest table and the keyframe table disagreed about the same five
fields, and the report said the digest was not comparing a field it was comparing. **That is the
argument for one table rather than a declaration at each site, demonstrated by accidentally
introducing the drift it predicts.**

`Control_StateDigest` is already a general primitive with three consumers (`--dump-state`, the
socket, the recorder). The membership rule is the piece it is missing, and every consumer gets it.

A small corroboration, found while this review was being written: **`CinemaMode` is mixed twice**,
once with the camera block ([CONTROL.CPP:1733](../../SOURCES/CONTROL.CPP#L1733)) and again with the
modal block ([:1753](../../SOURCES/CONTROL.CPP#L1753)). `M()` both mixes the value into the hash and
records its name, so it is hashed twice and takes two telemetry slots; names and values stay
aligned, so the output is correct, which is why it never surfaced.

Read the source and it is not carelessness, which is what makes it good evidence. `CinemaMode` is
genuinely both camera state and modal state, the comment above the second site justifies the modal
block rather than the repeat, and two reasonable groupings each claimed it. **A membership rule is
exactly what decides that**, and without one there was nothing for either author to be wrong
against.

One more thing that recording contributed, and it is a small vindication of work already done. The
contributor's own diagnosis of what breaks their replay: "what does get desynced (likely due to RNG
seed differences) is enemy knockback direction from certain types of attacks (specifically,
spacesuit laser cannon projectiles). This can stop a replay dead in its tracks." The instrument that
settles whether a divergence is a draw offset -- `rng.draws` in the digest -- was built
independently on the loose-clock branch for a different question. A contributor named the symptom
and the tooling for it already exists, unlanded.

## One input channel is not sampled at all, and a replay stops on it

**Closed on main as `f9bca648`, repaired by `861e1201`**, and the exact statement of what that
shipped is below the mechanism, because it closes less than it looks like it closes.

Reported from a real replay rather than a harness: the inventory replays correctly, item use and
selection included, and the session then **sits indefinitely on the save-name screen with the cursor
blinking**. That is a complete argument from the source rather than a lead.

`InputPlayerName` reads its characters from `GetAscii`
([GAMEMENU.CPP:1251](../../SOURCES/GAMEMENU.CPP#L1251)), and `GetAscii`
([KEYBOARD.CPP:108](../../LIB386/SYSTEM/KEYBOARD.CPP#L108)) reads `SDL_GetKeyboardState(NULL)`
directly. The recorder samples the polled key table, and a replay injects `TabKeys`, `Key`, the pad
axes, mouse motion and `Click` ([RECORD.CPP:1742](../../SOURCES/RECORD.CPP#L1742)). **SDL's keyboard
array is in neither list.** So the loop's exit condition is a keystroke that can only come from a
physically pressed key, the recording carries nothing about the name that was typed, and the replay
waits for a key that will never arrive.

**And the screen polls zero times while it is open.** Its loop presents and calls `GetAscii` and
never reaches `MyGetInput`, so `Record_PollHook` -- which is called from `UpdateKeyboardState`
([KEYBOARD.CPP:89](../../LIB386/SYSTEM/KEYBOARD.CPP#L89)) -- does not run for the whole time the
name screen is up. **A recording carries no polls at all across it, so a replay has nothing to
inject even in principle** *(measured elsewhere)*. That is what decides the shape of the fix:
reading the polled sample in place would read one frozen value forever, and the poll itself has to
be refreshed per iteration. The control harness is on the same clock, which is how this reproduces
without a recording at all -- a `key` hold is metered in polls
([CONTROL.CPP:1539](../../SOURCES/CONTROL.CPP#L1539)), so a hold scheduled with any delay never
starts and never expires while the screen is open.

Three things follow, and the third is the reason this sits above the sequencing rather than in it.

- **It is not a divergence, it is a stall**, so no digest reports it and no exit code carries it.
  The replay is not wrong about anything; it is waiting.
- **It cannot be fixed by recording more of what is already sampled.** The channel is outside the
  sampling point by construction, which makes it a question about where the recorder taps input
  rather than about what it stores.
- **The console has the mirror image of this same seam.** Keys typed at the console were recorded as
  gameplay input until the recorder learned to mute while it is open, because the recorder samples
  upstream of where `SOURCES/INPUT.CPP` clears them. One path put input into the file that the game
  never saw; this one leaves input out of the file that the game did see. Both are the sampling
  point being in the wrong place for a screen that reads input its own way.

**The unifying statement is broader than this screen, and it joins this finding to the command one.**
A loop that takes no input and advances no tick is **invisible to the recorder in both directions**:
a replay cannot inject into it, because injection happens at a poll that never comes, and a command
staged for it has neither a poll nor a tick to run at. That sentence lives in
[RECORDING.md](../RECORDING.md) and the tick survey rather than here, next to the code that makes it
true. It is the same property seen from the input side in this section and from the command side in
item 12, which is why both arrived at it independently.

**The detector cannot see this class.** A stale-poll counter reports polls where the reader handed
back the previous input; here the engine is not polling at all, so the counter never moves and the
log carries no complaint *(measured elsewhere)*. An instrument that counts a thing happening wrongly
is blind to the thing not happening, and this stall is the second kind.

**And the sibling caller was equally unreachable, which nobody had noticed because nothing had ever
tried to drive it.** Cheat-code entry reads the same function, so `box` typed at the pause menu
moved no game variable at all before the fix and sets `vargame[251]` to 3 after
*(measured elsewhere)*. It carries a quieter defect closed by the same change:
[CHEATCOD.CPP:204](../../SOURCES/CHEATCOD.CPP#L204) stores `(U8)Key` beside the character `GetAscii`
has just returned, and those were two separate reads of the device that agreed by luck. One read by
construction is the stronger property, and it was not the reason for the change.

**The cost is measured and it is small where it lands.** Two recordings differing only in how long
they sit on the screen: 1500 extra polls for 1810 bytes, so about 1.21 bytes a poll and 4.5 KB per
minute spent on that screen. A session that never opens it is byte-identical, 201 polls and 18,625
bytes either way *(measured elsewhere)*. The extra polls appear only where the screen runs.

**And a negative result worth keeping, because the next person to add a poll will want it.** Those
extra polls change what a harness `key` hold covers, since a hold is metered in polls and the menu
frames now take one or two more of them each -- roughly halving the menu frames a hold spans. That
was expected to move a fixture and moved none: the choice-menu, skip-modal and all eight menu-UI
arms stay green *(measured elsewhere)*. The poll metering has more slack in it than the arithmetic
suggests.

**The fix is the tap, not a second channel.** The tempting answer is a console verb per UI action --
proceed the logo, select a menu row, dismiss a dialogue -- so a recording carries intents. Most of
that is already carried: menus read the `Input` bits and `MyKey`, `MyKey` is `Key`
([INPUT.CPP:223](../../SOURCES/INPUT.CPP#L223)), and a replay restores `Key` along with the key
table, the pad and the mouse. Logo, menu and dialogue navigation all read through the tap already.
Exactly one screen reads around it, and routing that screen through the tap closes the stall in one
change instead of a verb family.

**It does not close the accessibility limitation the source carries a note about, and the reason is
worth reading before anyone claims it does.** Routing the screen through the polled sample reaches
every injector that writes `Key`, which is the recorder's replay
([RECORD.CPP:1890](../../SOURCES/RECORD.CPP#L1890)) and the control harness
([CONTROL.CPP:1567](../../SOURCES/CONTROL.CPP#L1567), which sets it deliberately and says so). It
does not reach the other two. `ApplyVirtualKeys`
([TOUCH_INPUT.CPP:207](../../SOURCES/TOUCH_INPUT.CPP#L207)) sets `TabKeys` and never `Key`, and a
pad button lands in the joystick tail at `TabKeys[256]` and above
([INPUT.CPP:220](../../SOURCES/INPUT.CPP#L220)), never in the first 256 and never in `Key`
*(measured elsewhere)*. **Two injectors that write the same array are not two injectors that write
the same field**, and a fix justified by "everything writes `TabKeys`" would ship believing it had
closed a limitation it had not touched.

**A second device fact sits in front of this one, and it decides whether the screen is reached at
all.** `ChoosePlayerName` calls `InputPlayerName` only when `LastInputWasKeyboard`
([GAMEMENU.CPP:1903](../../SOURCES/GAMEMENU.CPP#L1903)), and that flag is set only by a real
`SDL_EVENT_KEY_DOWN` ([KEYBOARD.CPP:157](../../LIB386/SYSTEM/KEYBOARD.CPP#L157)). It is in the
digest under no category, and no poll record carries it. So under `--headless`, and under any replay
where nobody has touched the keyboard, **the save-name screen is not reached**: the run takes the
other branch and writes a datetime name instead *(measured elsewhere)*.

Two consequences, and the second is worse than the stall.

- **The stall is conditional on the operator.** It requires a key to have been pressed during
  playback, which `rec play` typed at a console guarantees and `--replay` from a shell does not. "A
  replay reaches the save-name screen" is a coin flip rather than a property, which is exactly the
  kind of thing that makes a bug report irreproducible for the person receiving it.
- **A replay can write a different save name than the recording did, silently.** The recording took
  the typed branch and the replay takes the datetime branch, the two files differ by name, and
  **nothing reports it**: a save slot is in none of the digest's three categories, so no tick
  mismatch is raised and the replay exits clean. That is the membership rule's defect with a
  user-visible consequence attached, and it is the strongest argument in this document for stating
  the rule rather than leaving it implied.

**This one is being carried**, which is the decision the second consequence earned. Both points
above outlive it and are the reason it was found rather than the fact of it: a defect whose
reproduction depends on whether the operator happened to touch a key is irreproducible for whoever
receives the report, and that is a property of the missing field rather than of the reporter; and
nothing raised it, because a save slot is in none of the three categories, so the divergence exits
clean. **The rule predicted which defects would be silent and this was one of them**, which is what
a description does and an opinion does not.

Carrying it does not close the class or even the section. The keymap sibling below is untouched by
it, and the console seam is a different mechanism again. **One of the three members is closed by
adding a field and the other two are not**, which is the evidence that the class is about what the
format declares rather than about any single omission.

This is a third shape alongside the two above, not a repeat of either. The console seam is input in
the file the game never saw; the `GetAscii` seam is input the game saw and the file never carried;
this is a **fact about the device** that the game reads and the file was never designed to hold.

**What shipped, stated exactly.** The stall is gone -- a replay reaching that screen went from
killed at a 45-second timeout to finishing in 6 seconds with `201 ticks checked, first hash mismatch
-1`. The screen is in the stream at all, where it contributed nothing before, at 1.21 bytes a poll
and nothing for a session that never opens it. And cheat-code entry, which read the same function
and which nothing had ever tried to drive, works from an injector for the first time
*(measured elsewhere)*.

**What it did not close**, both carried above: the accessibility limitation, because touch writes
`TabKeys` and never `Key` and a pad button never becomes a scancode at all; and
`LastInputWasKeyboard`, which decides whether a replay reaches the screen in the first place and is
to be carried in the file rather than left to the operator's keyboard.
The source's own TODO now names which injectors reach the screen and which do not, which is the
smallest useful form of that.

**And one property of the format survives the fix: a replayed keystroke reproduces the key, not the
character.** The poll record carries a scancode, and `GetAscii` resolves it through the *replaying*
machine's keymap, so a name typed on a French layout replays through a US one as different letters
-- the same keys, a different file on disk, and a `PlayerName` the recording did not end with. That
is consistent rather than accidental: the format is scancodes throughout, and the binding tables
travel with the file while the keymap does not. **It is a third member of the membership rule's
defect class**, beside the five uncarried globals and `LastInputWasKeyboard`: something the game
reads, that no savegame restores and no header carries.

**A read-path change can move the poll count, and the poll count is part of the contract even when
the poll record is not.** Routing that screen through the polled sample means every caller of the
same reader now takes a poll where it took none, and one of them -- cheat-code entry -- runs
whenever a key is pressed in the in-game menu. During a replay a poll is a record consumed from the
file, so a build that polls more often than the build that recorded can run past the end of what the
file holds, in a session where the player did nothing unusual. **It reproduced.** One recording made
before the change, replayed on both binaries, three runs each and deterministic: `first hash
mismatch -1` with 0 ms of drift before, and `first hash mismatch 21` with 128 ms of drift at tick 21
after *(measured elsewhere)*. Telemetry named it rather than leaving it to be inferred --
`obj[0].LastTimer` 128 apart, and the same 128 on three other actors. The animation anchors, not the
simulation: the menu closed sooner than it had live, fewer presents minted fewer steps, and every
actor was stamped off the moved clock. Repaired by putting the poll at the screen that genuinely
lacks one instead of in the shared reader.

So the reasoning that declined a format bump -- *a read path changes no field* -- is true and
insufficient. **The stream's shape is a contract in its own right**, and this is the membership
rule's sibling: the rule asks what state both ends must agree on, and this asks what they must agree
on about the *sequence*, which nothing declares either.

**And it hid from the field built to catch exactly this.** Both runs report `stream drift first at
poll -1` and both end at poll 505, the file's own count: the sync markers are sparse,
`replay_take_sync` resynchronises after reporting, and the stream is consumed whole either way. What
moved was **how many polls fall between two ticks**, which nothing reports directly. The digest
caught it and the drift counter did not, which is the reverse of what the instrument was named for
-- so a sweep aimed at the drift field would have cleared this, and reading the verdict is what
found it.

**The rule underneath decides the next case as well as this one.**
Input the player gave the *game* belongs in the file as input; input the player gave the *console*
belongs in it as a command. A command is the player's intent and is correct to replay as intent. A
menu keystroke is not an intent, it is what happened, and replaying it as "select the third row"
would quietly do something else the day the menu gains a row -- which is precisely the property a
recording exists to not have. Verbs are the right tool for *driving* the game, in tests and
repro cases, and the wrong tool for *recording* it.

**And it bounds the modal finding in the sequencing below.** A player-opened inventory replays; a
console-verb-opened one diverges at the first digest after it. Those are different claims about
different entry paths, and the player-path evidence here is what keeps the second from being read as
the first.

## Telemetry, and what it costs

"Great telemetry" is the second principle, and the digest-plus-verbose design serves it well: a
divergence names the field, under the same name the digest mixes it by, with no separate name table
to drift. That part is right, and the caps discussed above are the part that is not.

Telemetry is opt-in, armed by `--record-telemetry` or `rec start verbose`. A branch that made it the
default
was built, measured and then parked, and **the reason it was parked is the best argument in this
review for the caps being a real defect rather than a nuisance.** Telemetry runs to a couple of
kilobytes a tick against a baseline of about **20 bytes a tick**, and CPU is not the constraint at
all. Both halves of that were stated wrongly here before they were measured by slope. The 101 bytes
this document quoted as the plain baseline is the size of a *keyframe record*, and a keyframe is one
tick in 32, so amortised it is about 3.2 bytes a tick; recording the same session at 200 and 800
ticks and taking the difference -- which cancels the fixed header and the two inline savegames --
gives 19.8 bytes a tick plain against 2698.8 with telemetry *(measured elsewhere)*. On CPU, five
repeats of each give 4.4090 ms a tick plain against 4.4900 recording, so the digest, the keyframe and
the file write together cost at most 0.081 ms a tick, about 1.8%. **Bytes are the constraint and
cycles are not**, which decides how any future field earns its place.

**Any single figure for that is a figure about one scene, which is worth getting right because this
document has quoted two of them as constants.** The count is written per tick -- `u32 tick, u16
count, count * s32` -- and the digest mixes per-actor fields, so a cube with more actors in it is a
longer tick. Two sweeps over overlapping but different sets of contributed files give **434 to 733**
across seven and **434 to 956** across five, with up to **seven** distinct widths inside a single
file
*(measured elsewhere)*. At four bytes a value plus a six-byte record head that is roughly **1750 to
3830 bytes a tick**, against 2698.8 measured by slope on one session. That two people sweeping "the
contributed recordings" measured different file sets is its own small instance of the coverage point
above. A transcript showing 668 values is an honest record of what one run printed in one
scene; it becomes wrong only when it is lifted out and cited as the format's width, which is what
happened here twice.

So the rule this review kept stating -- cite the byte count with its value count, because the value
count says which regime the figure is from -- was half right and is worth correcting rather than
quietly dropping. **The value count is not a constant either.** It is a property of the scene, and a
per-tick cost quoted without the range it came from cannot be compared against another one. The
per-tick cost is at least flat in session length, so this is a transfer problem rather than a
perturbation one, and transfer is what the attach-it-to-a-bug-report use depends on.

**The size of that problem was badly understated until this week, by a bug that happened to be the
same order of magnitude as the thing it was hiding.** A real contributed session of 90,692 ticks is
96.7 MB, and 89.5 MB of that is analog blocks: 4,472,955 polls of 4,473,043, 100.0%, with `mdx` a
constant 8 on every one *(measured elsewhere)*. The block is written whenever any axis is non-zero
([RECORD.CPP:1429](../../SOURCES/RECORD.CPP#L1429)), so one stuck mouse axis puts twenty bytes on
every poll of a half-hour session. **92% of that file is a single unchanging value repeated four and
a half million times.**

Correct for it and the telemetry arithmetic changes character:

| | Size | Multiple |
|---|---|---|
| As measured, telemetry off | 96.7 MB | -- |
| As measured, telemetry on | ~255 to ~444 MB | 2.6x to 4.6x |
| Analog fixed, telemetry off | ~7.3 MB | -- |
| Analog fixed, telemetry on | ~166 to ~355 MB | **23x to 48x** |

(The telemetry rows are ranges because the per-tick width is: 1750 to 3830 bytes over 90,692 ticks
is 159 to 347 MB on top of the recording. A single scene's figure would give a tighter answer to a
question nobody asked, since a half-hour session crosses many cubes.)

So **fixing the stuck axis does not shrink the telemetry problem, it stops hiding it.** A 3x
overhead is arguable; twenty to fifty times on a file that would otherwise be 7 MB is not, and the
range is what the default has to be held against. Both fixes are worth having and the order matters only for the
arithmetic: nobody should size compression work, or conclude recordings are inherently large,
against a 97 MB figure that is 89 MB of padding.

The analog fix itself needs no design decision -- a per-field presence bit, or storing the block on
change rather than on non-zero, either of which the reader learns once.

Whichever of those two branches lands second re-measures rather than scales, so there is a window
in which the merged figure is stale by one number. That is the reason to carry the basis with it.

**Against which the report names at most 24 values.** 3 ticks by 8 fields, however much the file
holds, and on main `dump_recording.py` reports counts rather than values, so nothing reads the rest
offline either. Paying that much for something unreadable past line 24 is not a trade worth making,
which is why the flip was parked.

**That reasoning is already out of date, and the replacement is stronger.** The offline reader
landed while this review was being written (#622, `4aaf7bd1`), so "unreadable" is simply false of
the file now: `dump_recording.py tele-changing` names the values that move, with no engine and no
preconditions. It remains true of the replay's own report, which is the cap. What moved the other
way is the size: the stuck-axis correction above makes the overhead ~35x rather than 3.2x, an order
of magnitude worse than when the decision was taken.

So the parking holds, on entirely different legs from the ones it was decided on -- the caps are
unchanged, the file is now readable offline, and the size argument is an order of magnitude
stronger. Anyone revisiting the default should argue against those. **"Nothing can read it" is
retired and should not be repeated.**

So the caps and the default are **one change and not two**. Separately each is weak: uncapping a
report nobody's recording carries the data for is theory, and defaulting on a payload nothing can
read is waste. Together they are the feature. That is a sharper conclusion than this review reached
on its own -- item 4 had already paired the CLI opt-out with uncapping the report, and this is the
same line one step further along.

The CLI asymmetry that pairing was aimed at is moot while telemetry is opt-in: there is nothing to
opt out of. What survives is the requirement pointing the other way, and it is worth keeping as a
**precondition on the flip** rather than as an item of its own: *if the default is ever turned on,
`--record` gets the opt-out `rec start` has in the same change, not after it.* `--record` and `rec
start` are the same operation reached from two places, and shipping a 3x cost that only one of the
two doors can decline is the version to refuse.

What shipped instead was smaller and unrelated to the default: a stale telemetry ask on two failure
paths, a leaked temp directory in the suite, and the measured figures written into
[RECORDING.md](../RECORDING.md). Ledger item 5 is unaffected by any of it.

**And one defect that was open for most of this review's life, closed while it was being written.**
`--verbose` used to do double duty through one flag: it armed the recorder's per-tick value store
*and* it turned on the scene, hero and modal-marker logging. #623 (merged, `c7617da8`) separated
them. `--record-telemetry` now arms the recorder through a new `Control_RecordTelemetry()`, and
`--verbose` does what its help text always said it did.

Kept here because the diff does not explain the shape, and a reader asking why the flag is split
this way will not find the reason in it. **The sharpest form of the defect was not that one switch
named two behaviours, but that only one of the two was documented.** `--help` said `--verbose` would
"log scene and hero state as the run proceeds" and stopped there, so someone passing the flag to
find where a headless run was hanging had no way to learn they had also turned on kilobytes a tick
in any recording that run made. A documented behaviour and an undocumented one sharing a switch,
where the undocumented one was the expensive half. That framing is what made it a fix rather than a
rename.

**And one observation survives the merge.** `Control_IsVerbose()` now has five call sites
(`INVENT.CPP:1041`, `INVENT.CPP:1458`, `MESSAGE.CPP:2099`, `PLAYACF.CPP:377`, `PERSO.CPP:2531`),
plus one direct `if (s_verbose)` read at `CONTROL.CPP:1149` that never went through the accessor at
all -- six sites, all of them logging. A split that had moved only the accessor calls would have
been correct here, but **correct by luck rather than by design**: it is correct only because the one
site that bypasses the accessor happens to be a logging site. That is still true of the code as
merged, and it is the kind of thing worth knowing before the next person assumes an accessor is the
whole surface of a flag.

Line numbers against main `def3839e`, and re-grepped rather than adjusted at every rebase. The
direct read has moved twice since the split landed -- 1123, then 1134, then 1149 -- and neither move
came from the `--verbose` work: the second was a new `--dump-state` field and a mouse-injection fix,
both unrelated. "No drift from my change" is not "no drift", which is the reason to re-grep on a
schedule rather than when something plausibly relevant merges. The general form is worth more than
the instance: **a check scoped to one change cannot certify a property of the tree, and the more
carefully it is scoped the more authoritative its wrong answer sounds.** The report that these
numbers had not moved was backed by a real line count of a real diff, which is exactly what made it
persuasive.

## Portability: what the header declares, and what it does not

`numeric.rng` and `numeric.long_double_bits` are the right idea -- traits rather than a platform, so
the file says what must match rather than when it was written -- and the glibc-compatible in-tree
generator is the choice that made Linux/Windows round trips work. That is settled and good.

The gap is that **`engine=` cannot distinguish two builds.** It carries `LBA2_VERSION_STRING`,
resolved from the checked-in `VERSION` file plus a `-dirty` marker, so two builds either side of a
gameplay-affecting fix read identical -- and so do two builds of the same source at different
optimisation levels or from different compilers. The research doc proposes a hand-bumped
`sim.compat=N` for the first half of that. I would not start there: a number a human has to
remember to bump is a thing to forget, and it says nothing about the second half.

Start with what cannot be forgotten. The mechanism is already there: the header carries
`build.flags` ([RECORD.CPP:547](../../SOURCES/RECORD.CPP#L547)) from `BUILD_FLAGS_STR`
([CMakeLists.txt:165](../../CMakeLists.txt#L165)), and it is already compared -- absent from the
ignore list, so a difference is already named at the top of a replay. It carries `SOUND_BACKEND`,
`MVIDEO_BACKEND` and `ENABLE_ASM`, and neither the compiler nor the build type.

**Add `build.compiler` and `build.build_type` as their own lines, rather than appending to
`build.flags`.** Appending is one line of CMake and it is the wrong line, for a reason the header
states about itself: "One line per key rather than a digest: `rec info` diffs the header line by
line, so a named line reports the key that differs, and a digest could only report that something
did" ([RECORD.CPP:516](../../SOURCES/RECORD.CPP#L516)). A single string holding the sound backend,
the ASM switch, the compiler and the build type is a small digest of exactly that kind -- it reports
that *something* about the build differs and leaves the reader to eyeball the string.

That matters more once the `settings.*` gate above exists, because the fatal-versus-advisory split
then has to be expressible per key. `SOUND_BACKEND` is not provenance: a null sample driver makes
`IsSamplePlaying` an unconditional no, which is a different branch, and is the whole reason
`mode.audio` is its own line. Compiler version is pure provenance. Welded into one key they cannot
be treated differently, and the choice becomes making the whole line advisory -- losing a contract
check that exists today -- or fatal, refusing every replay built by a different compiler patch
release. Separate lines cost two CMake variables and two lines in the `snprintf`, with no format or
reader change, since the header is `key=value` text and `RecFmt_ReadStr` finds any key.

Worth noticing that `build.flags` already welds three switches together, so this is a line the
header's own rule was already bending on. Appending would deepen that rather than introduce it.

**And the existing weld belongs with the gate rather than on a tidy-up list**, because it is the
same question asked of a different key. `SOUND_BACKEND` is not provenance: a null sample driver
makes `IsSamplePlaying` an unconditional no, which is the branch the ambience work turned on and the
reason `mode.audio` earns its own line. `MVIDEO_BACKEND` and `ENABLE_ASM` mostly do not change what
the simulation computes. So one line currently mixes a contract with two pieces of provenance, and
the moment `settings.*` becomes fatal, `build.flags` is the next line that cannot express the split
it needs. Not urgent; sequenced with the gate rather than after it.

**Justify the lines as provenance, not as a known fault.** The evidence that optimisation level
moves the simulation was among the figures withdrawn during this review, so the honest argument is
"a report that fires should say which two builds it was between", not "because builds diverge". The
dead figure should not be resurrected as the justification for the fix.

And leave the compiler's patch version out. Compared and warning-only, `13.2.0` against `13.3.0`
warns on every replay, and a warning that fires when nothing is wrong is the one that gets ignored
when something is -- which is the same reasoning that keeps `build.platform` out of the comparison
entirely. Vendor, major version and build type carry the diagnostic value without the noise.

`sim.compat` becomes worth adding later, when there is data on how often these lines fire falsely.

One note for whoever eventually measures a same-source divergence, since a figure claiming one was
withdrawn during this review and someone will re-take it. **Do not reach for x87 excess precision as
the explanation on x86-64.** `float` and `double` go through SSE there, so `FLT_EVAL_METHOD` is 0
and there is no excess precision to spill; `long double` spills at full 80-bit width, so
optimisation level does not change its rounding; and FMA contraction is unavailable, because the
baseline target is plain `x86-64` (`LBA2_NATIVE_ARCH` is `OFF` at
[CMakeLists.txt:76](../../CMakeLists.txt#L76)) and FMA3 needs Haswell. The `long double` and
`lrintl` work in `LIB386/3D` is doing what it was built to do. The likelier explanation would be
uninitialised reads -- state whose value depends on layout the optimiser rearranges -- and if that
is ever confirmed it is a much better outcome, because it means there is UB in the simulation and
the recorder is the best instrument this project has for locating it. Named here as the hypothesis
to test first, not as a finding.

### The one clean cross-platform number

Re-measured on merged main with `--load`, after an earlier version of it was withdrawn along with
three other figures off a broken replay arm. Same 861-tick recording, and it came back identical --
but now with clock drift 0 rather than 224 ms, and with only the mantissa width left differing
*(measured elsewhere)*:

```
[rec] 2 mode line(s) differ: engine (dirty tag), numeric.long_double_bits=53 vs 64
[rec] 861 ticks checked, first hash mismatch 0, clock drift max 0 ms
tick   0 differs: cam.beta 2231/2239  blackpal 0/1
tick 192 differs: cam.beta 3106/3109  blackpal 0/1
tick 224 differs: blackpal 0/1
```

`cam.beta` differs by 8/4096 of a turn, about 0.7 degrees, decaying to nothing by tick 224, on a
session where every other simulation field matches. That is the only clean cross-platform difference
anyone has, and it is smaller than every same-machine difference that was claimed and withdrawn --
which is an ordering argument for the ARM work on its own.

**One caveat has to travel with it.** The macOS build is `0.13.0-dev`, from before #616, so the
comparison is cross-base as well as cross-architecture. The number is what it is; attributing it
specifically to ARM arithmetic wants a macOS recording from a current build, which does not exist
yet.

**And the `blackpal 0/1` beside it is not ARM at all.** It is the digest membership problem
appearing in the same output as the finding: recorded 0, replayed 1, because the replay's `--load`
fades in. A field in none of the three categories, producing a false positive alongside a true one,
in a report a reader has to separate by hand. That is the clearest single illustration of why the
membership rule is worth having.

## A reader cannot step over a record it does not know, and three items follow from that

Every record is `[flags][payload]` with the payload's length implicit in its type: a poll's length
is in its own flag bits, a tick record is a fixed size, and the keyframe, telemetry and command
records each carry their count or length *inside* the payload, findable only by a reader that
already knows the layout. **So a reader meeting an unknown type byte cannot find where that record
ends.** Unrecognised does not mean skippable; it means lost, and recoverable only at the next sync
marker up to 64 polls later.

That is why the dispatch is a whitelist rather than a default case
([RECORD.CPP:1779](../../SOURCES/RECORD.CPP#L1779)) and why its fallback is a resync rather than a
step-over.

**The file contains its own counter-example, with the reasoning already written down.** The snapshot
chunk is framed `[op][len][payload][len][magic]`, and the comment beside it
([:1821](../../SOURCES/RECORD.CPP#L1821)) says why that is better: "the length is right there, so
skipping it costs nothing and keeps a reader that meets an unexpected chunk on the stream instead of
hunting for the next sync marker 64 polls later". One record type is self-delimiting, for the one
case where a torn write was the live risk, and the argument for generalising it is in the tree in
the author's own words.

Three things this document already carries separately are consequences of it:

- **Adding a record type costs six sites** -- the whitelist and the step-over chain, which have to
  agree and are not made to; two positional probes after the tick record; the tick hook's leading
  scan; and `dump_recording.py`, a second implementation with its own copy of the table and no
  compiler to notice it going stale.
- **Missing one fails three ways, and one has happened.** The comment at
  [:1862](../../SOURCES/RECORD.CPP#L1862) records `0x71` falling out of the chain into the poll
  decoder, where `flags & 0x01` is true of it, so the chunk's length bytes were read as a count of
  changed keys and the savegame behind them as the keys: "a replay pressing input the recording
  never held".
- **The sync markers exist because the reader can get lost**, which is the compensation pattern this
  review names elsewhere, arriving in the format layer rather than in the clock.

**What follows is narrower than the finding.** Giving every record the snapshot's framing is a
strong format break, so it belongs at a version bump someone is making anyway rather than on its
own. And the cost is unmeasured: a poll record is about a byte today, so a per-record length could
be a material fraction of the file. **Nobody has that number**, and it should be got before the
decision rather than after. The five-minute version, if the answer is not now, is writing the
property down where the next person meets it, because it is nowhere in the tree and it is what makes
someone design into a wall.

## Three clock facts worth keeping separate

`TimerRefHR` is non-monotonic, and each time it has been measured the scale has grown. In a
600-tick scripted session at `c00a0406`, per-tick deltas were 594 of exactly 16 ms, one +32, one
+240, and one of minus 4992 ms -- the clock going backwards about five seconds at a cube change
*(measured elsewhere)*.

**Read offline from a real 90,692-tick session, the scale is minutes and the cause is different.**
36 backward jumps, the worst of them minus 436,880 ms, landing on a handful of repeated values. The
dominant term is not scene change: **it is save loading.** The savegame carries `TimerRefHR`, so
every load reinstalls that save's baseline, and a session that loads repeatedly keeps being thrown
back to the same few readings. The arithmetic consequence is the striking part -- 90,692 ticks that
should span 24.2 minutes of game time span 3.5 *(measured elsewhere, from the file, with no engine
in the loop)*.

The third fact is that none of this breaks replay: the recording carries the refs and the replay
reproduces them, drift 0, including across cube changes. That still holds and should not be quietly
dropped now that the magnitude is larger.

**The rule that falls out of all three, and it is the usable form:** `TimerRefHR` is not a valid
rate numerator across a transition. Measured at minus 4096 ms across a single `cube` change, because
a scene change *installs* a clock rather than advancing one *(measured elsewhere)*. So any
calculation of the form "game time elapsed over this window" is reasoning from a number that can be
negative, whenever the window contains a load or a scene change --
[CONTROL.md](../CONTROL.md) now says where its monotonic advance stops being meaningful. This is the
same caution as the duration note below, stated as a predicate somebody can check rather than as an
anecdote about one session.

The three belong in different places. The jump is an engine defect with consequences of its own
([TIMING.md](../TIMING.md)); "it breaks replay" is not among them and any note saying so should be
corrected rather than carried.

The minutes-scale version is best read as a **caution for anything written next**, rather than as a
bug report against anything existing. No current consumer was found to be broken by it -- that was
checked, and a candidate was withdrawn. But the recorded clock stream sums to a seventh of the
elapsed time, so any future technique that orders events, measures a session length or answers "how
long did this take" from a recording cannot use `TimerRefHR` as its key without handling the
rewinds. That is worth knowing before such a thing is built, which is cheaper than after.

## What Doom settles, and the one place it argues against this review

Doom 3 is the model for the layer the recorder sits at, and the original Doom is the more useful
comparison for the questions this review raises, because it is a lockstep simulation whose demo
carries no state at all. Both are read in
[plan/RECORDING_RESEARCH.md](RECORDING_RESEARCH.md); three of their choices bear directly on the
sections above and one of them cuts against the framing.

**Doom's demo has no oracle, and that validates the largest decision here.** `ticcmd_t` carries a
two-byte `consistancy` field, `G_Ticker` fills it from `players[i].mo->x`, and a mismatch is
`I_Error` on the spot. But the check is guarded on `netgame && !netdemo`, so **a desynced demo plays
out silently.** That is precisely the failure mode the opening section of this review is about,
committed by the prior art, and it is why "a recording carries its own per-tick oracle" is the
design's most valuable property rather than an expensive extra. The field is worth taking; its
placement is the thing to avoid. Anyone arguing the digest is too expensive should be shown this
first.

**The modal gap is one seam, not two, and Doom prices half of it.** The research doc records that
modal time has no oracle: a session that sat in a dialogue choice held 707,624 polls against 1,472
ticks, so roughly 580,000 polls had nothing checking them. The measurements above add the other
half -- a modal is *also* unpaced. Both come from the same place: **a modal loop mints game time
without reaching the tick hook**, so neither the oracle nor the pacer follows it in. One seam, two of
this review's findings.

The pacing half is narrower than an earlier draft of this section had it, and the imprecise version
sends a reader to the wrong file. The pinned clock
mints virtual time from **three** places, not two: `Timer_FixedDtAdvance` (the tick),
`Timer_FixedDtPresent` (an extra present) and `Timer_FixedDtPump` (a non-presenting wait). The
recorder's pacer sat on the first. **Both of the others are the modal ones** *(measured elsewhere)*.

Doom's answer to the oracle half is the cheap one and it fits: two bytes a poll over the modal's own
state -- which item is highlighted, what has been chosen -- is about 1.4 MB across those 707,624
polls, against a stream already measured in megabytes. Running the full tick digest per poll would
cost more than the recording it protects; this would not. It checks only that both runs were at the
same place in the modal, which is the whole of what is missing.

The pacing half has a measurement now, and it is worse than the seam argument implied.
`FadeToBlack` (SOURCES/AMBIANCE.CPP) waits out FADE_DELAY, 200 ms of *game* time, and under a pinned
clock each iteration calls `Timer_FixedDtPump()` which hands it 16 ms of that for free. Instrumented
per step: **208 ms of clock in 26 ms of wall, eight times real speed** *(measured elsewhere)*.

**And the same run's overall rate read 1.02x**, because the paced main loop averages the spike into
nothing. That is a limitation of this review's own item 2, and it should be read as one: **an
aggregate rate assertion cannot see a modal.** The rate arm is still the right guard for what it
guards -- it catches a recorder that slows the run it observes -- but a session can pass it while a
player watches transitions race. A modal-aware check is a different instrument, and Doom's two-byte
per-poll field is the oracle half of it rather than the pacing half.

**And the place Doom argues against the observer framing.** `G_WriteDemoTiccmd` packs the command
into four bytes, rewinds the pointer, and reads it straight back over the live command, under the
comment `// make SURE it is exactly the same`. The recording session therefore runs on the same
truncated input the playback will. That is a *deliberately non-passive recorder*: it degrades the
session it observes so that a lossy encoding cannot become a divergence source. id accepted coarser
turning while recording rather than give up the guarantee.

`Record_PollHook` does not do this. The capture path writes the poll and leaves live state alone,
while `replay_inject` substitutes a reconstruction, and the two differ in one field -- pad presence
is `s_rsx != 0 || s_rsy != 0` on the replay side and `JoystickIsPresent()` on the recording side.
The comment defends it by inspecting the only consumer and concluding that a poll with no deflection
and a poll with no pad behind it are the same poll. That is true today and it is an argument about
one call site staying the only one.

This is worth resolving in Doom's direction, and it does not cost the passivity argument anything.
"Passive" here means *the recorder does not change what the simulation computes*; it has never meant
*the recorder writes the file and looks away*. Calling `replay_inject` at the tail of the capture
path makes record and replay agree by construction rather than by an argument that has to be
re-made whenever a field is added -- and since the recorded run then runs on exactly what a replay
will feed it, it makes the recording *more* faithful to what the player saw, not less. Cheap,
structural, and it removes a future divergence source rather than a present one.

**Doom's version byte is the argument against `sim.compat` starting life as a refusal.**
`G_DoPlayDemo` printed "Demo is from a different game version!" and refused on any mismatch, which
was too coarse to survive; the source ports that outlived it settled on compatibility levels, naming
the behaviour rather than the build. That is the reasoning behind reporting `build.compiler` and
`build.opt_level` rather than refusing on them, in the portability section above.

## What not to do

**Do not split the RNG for the recorder's sake.** Doom's `P_Random`/`M_Random` split is the right
shape and the analysis behind it is sound: 17 of 54 draw sites are non-simulation, and the split
would kill the `DetailLevel` divergence at tick 235 and the ambience half of the audio problem at
the source. But it was measured not to be what unblocks the loose-clock step -- a draw counter in
the digest shows both ends drawing the same number of times at and before a divergence that
reproduces five times out of five -- and that is already documented as of #619. It also invalidates
every committed baseline, corpus digest and existing recording on one commit. That makes it a
[BIT_EXACTNESS.md](../BIT_EXACTNESS.md) decision to be taken when one is being taken anyway, not a
recorder work item.

**Do not wait for the engine/render ladder -- but do not read its total cost onto its first rung
either.** The recorder's clock latch exists because the engine has no tick of its own: a present is
a tick, `BoxBlit` ([DIRTYBOX.CPP:396](../../LIB386/SVGA/DIRTYBOX.CPP#L396)) opens with a call to
`Timer_FixedDtPresent()` ([:403](../../LIB386/SVGA/DIRTYBOX.CPP#L403)), and the observer had to
build a clock because the observed system had none.
[ENGINE_RENDER_SPLIT_RESEARCH.md](ENGINE_RENDER_SPLIT_RESEARCH.md) prices the cure, and D and E in
its ladder are genuinely large and genuinely not urgent.

**Step A is not, and this review had it mis-sorted.** "A tick the engine owns; presents never
advance the clock" is priced there as *small*, *changes no behaviour*, and "mostly a consolidation
of machinery that already exists in TIMER.CPP" -- and it retires `Timer_FixedDtPresent`,
`Timer_FixedDtOverlayPresent` and the recorder's frame-clock latch, which is ledger item 3. A
refactor whose deliverable is three deletions is the cheap kind, and it ends the present-equals-tick
class outright rather than patching its next instance.

### The compensations are already the architecture

The argument for taking it is not that the split is elegant. It is that the parallel clock built to
avoid it is now larger than the thing it avoided, and the shape of its API says so.

| | |
|---|---|
| Docs circling the clock | ~1,900 lines across MOVEMENT_FRAMERATE, FIXED_DT_PLAN, FIXED_DT_RESEARCH, RENDER_INTERP_PLAN, ENGINE_RENDER_SPLIT_RESEARCH, TIMING |
| `Timer_*` fixed-step entry points | 10 |
| Call sites | 34, across 8 files, two of them in `LIB386` |
| Entry points that exist only because a present is a tick | **3 of 8** |

Those three are `Timer_FixedDtPresent` (presenting advances the clock), `Timer_FixedDtOverlayPresent`
(some presents must not), and `Timer_FixedDtPump` (a non-presenting wait needs time anyway). **The
middle one is the tell.** It is a public function whose whole job is to say *this present is not a
tick*, and it exists because the console's every-frame redraw silently doubled the game clock until
somebody replayed a session and noticed. When a timer API needs a name meaning "except this one",
the taxonomy underneath it is wrong.

So the position is not "avoid a large refactor". It is: the parallel clock was built **and** the
compensations were kept, which costs more than either end. Each compensation is individually correct
and cheap, and each is a place someone has to know a rule that is written down nowhere central --
which is the confident-wrong-answer family in
[BUG_HUNTING.md](../BUG_HUNTING.md) wearing a different costume.

One piece of step A's machinery has already arrived, unplanned: the modal pacing work funnels all
three mint sites through a single `FixedDtStep()`, which is the consolidation point step A needs. It
was paid for by a player saying transitions were too fast -- not by a refactoring budget, and not by
anyone reading the ladder.

**Read that as a prediction the ladder can be judged against rather than as an observation about one
rung: rungs that a bug walks into get built, and rungs that need their own justification sit.** It is falsifiable, which is the point of putting it in writing. If a year from
now B and C have been built deliberately, the prediction was wrong and the ladder was a schedule
after all. **Two data points so far, both from the same afternoon**: the pacing funnel arrived
because a player said transitions were too fast, and the consolidation step 10 needs arrived inside
it. A third would make this worth acting on rather than merely recording. If instead another rung arrives sideways, attached to a symptom, then
[ENGINE_RENDER_SPLIT_RESEARCH.md](ENGINE_RENDER_SPLIT_RESEARCH.md) is a **map of what will be cheap
when something walks into it**, and it should be read and maintained as one. The corollary for
anyone planning: the useful question about a rung is not "is it worth doing" but "what symptom
would arrive at it", and a rung with no plausible symptom is one to leave on the map.

**And an earlier draft of this section got the relationship wrong, in a way worth correcting rather
than quietly fixing.** It claimed the modal pacing gap and that doc's step B -- one shared pump for
the modal loops -- were the same change reached from opposite ends, and therefore that the recorder
had handed the ladder an independent customer. They are not the same change. Step B is structural:
it gives the modal loops one pump to share. The pacing fix makes the *cost* uniform at the single
place virtual time is created, and touches no loop structure at all. It fixes what a player feels;
step B fixes how the loops are built.

That distinction matters in both directions. It means the pacing work does not need the ladder, so
it can and did proceed without it. And it means **step B stays open and stays worth doing** rather
than being quietly marked as absorbed by a smaller change -- which is what the earlier framing would
have done to it.

**Do not chase the 224 ms replay clock offset**, or the other withdrawn figures below. They were
artefacts of a replay arm with no `--load`, on a base that predated #616.

## The module, and the one refactor worth doing

`RECORD.CPP` is 2848 lines against `RECORD_FORMAT.CPP`'s 208, and it carries path resolution,
header text, binding save and restore, snapshot orchestration, a three-state reload machine, clock
control, frame pacing, replay verification, telemetry, compression and console plumbing. That is
the session manager and the stream codec in one translation unit.

I would not propose splitting it on size. I would propose splitting it on the one friction that has
already cost someone a bug: **`Record_Start()` does not start recording.** On the mid-session path
it writes a snapshot, requests a reload, and returns 1; `record_begin()` runs two ticks later. So
every piece of intent is parked in a module-level static to cross that gap, and correctness depends
on every early return remembering to clear it. Two such clears had to be added when one flag's
polarity flipped, purely to stop a stale value costing the *next* recording its telemetry.

A `T_RecPending` struct, set in one place and cleared in one place, holds it. Contained, testable
without retail data, and it is the piece that stops the deferred start producing a new bug each time
the recorder gains an option.

Smaller and also real: the console splits a line on spaces and has no option parser, so `rec start
quiet` and a recording named `quiet` are the same string. Every keyword the verb gains permanently
steals a filename. Documented at `CONSOLE_CMD.CPP:386` rather than fixed. Fine to leave; worth not
adding a third keyword to.

## Sequencing

Ordered by what makes the next thing safe, not by size.

1. **Audit the replay's entry conditions**, in the shape of #616. Every precondition a replay cannot
   establish must refuse and name itself rather than proceed and report a tick. This is first
   because it is what makes every measurement anyone takes afterwards trustworthy, and the cost of
   skipping it is on record. Smaller than it sounds: `replay_report_mode` returns `void` and needs a
   return value, `mode_line_ignored` already carries the advisory half, and the fatal half is
   probably the `settings.*` prefix on its own. Splitting `SOUND_BACKEND` out of `build.flags`
   belongs here rather than later, since it is the same question asked of a key that cannot
   currently answer it.

   **The suite already contains an instance, and it was passing for the wrong reason.** An arm
   asserted that a recording whose start snapshot is refused checks zero ticks. It does not check
   zero: the damage used keeps every byte and corrupts only the tail word, so the chunk is stepped
   over by its own length and the 301 ticks behind it check clean. The arm passed because the parse
   found no summary line and the shell defaulted the count to 0 *(measured elsewhere)*. So the
   measured behaviour is a replay that **refused the state its recording started from and answered
   anyway**, which is this item's argument with an artefact attached rather than a principle. The
   arm now splits its assertion by damage kind and carries the measurement; the refusal policy
   itself is still this item's to decide.
2. ~~**The loose-clock passivity arm, as a rate assertion.**~~ **Done**, in #625: a rate arm in
   `test_record_replay.sh` carrying the "the obvious test does not work" reasoning in its comment,
   and validated by breaking it. Recorded here rather than removed, because the reasoning is the
   reusable part -- under a loose clock two runs legitimately part, so a state diff is flaky by
   construction and gets "fixed" by pinning the step, which is what it exists to rule out.
3. ~~**The digest membership rule**, in the three-category form: the savegame carries it, the file
   carries it, or it does not reach the simulation.~~ **Done**, in #650 (`a2affb54`), and the shape
   moved while it was built, which is the part worth keeping: four classes rather than three,
   because *a load restores it* is not *the savegame carries it* -- `Island` and `CubeMode` are
   re-read from the cube's data file, so a name-grep over `SAVEGAME.CPP` both manufactures defects
   and hides them -- and because a value that is not simulation state at all needed its own name
   rather than being filed under loose. The mechanism is the class being a required argument at the
   point where a field is hashed, so a field cannot be added without answering the question. Argued
   in full under "The rule shipped" above and in
   [plan/DIGEST_MEMBERSHIP.md](DIGEST_MEMBERSHIP.md). Two parts are not done: `--dump-state` and the
   socket do not have the rule, and `FollowCamera` is the one field it names and cannot yet honour,
   deferred to #652 because the honest repair is a general one about settings a replay borrows.
4. **Uncap the divergence report on the file.** The telemetry principle's own failure, and the
   thing currently blocking a feature: default-on telemetry was parked because 200 MB buying 24
   readable values is not a trade. The cap lift and that default are one change. If the default is
   ever flipped, `--record` gets the opt-out `rec start` has in the same change, not after it.
5. **`build.compiler` and `build.build_type` as their own header lines**, vendor and major version
   only. Two CMake variables and two `snprintf` lines; no format or reader change. Justified as
   provenance so a report says which two builds it fired between, not as a fix for a divergence
   whose measurement was withdrawn.
6. **The modal seam, both halves at once.** A modal presents without ticking, so it is unpaced *and*
   unchecked. Doom's two-byte per-poll consistency field closes the oracle half for about 1.4 MB on
   the worst session measured. The pacing half is **done**, merged as #630 (`cf561191`):
   a funnel rather than a restructure, putting all three mint sites through one `FixedDtStep()` in
   `TIMER.CPP` so a step costs a step wherever it is minted, behind a new `Timer_SetFixedDtPaced()`
   and off by default so a batch run still outruns real time. Measured after: the same fade takes
   208 ms of wall for 208 ms of clock, and step counts are byte-identical either way, which is the
   determinism argument -- pacing spends wall time and touches no arithmetic the simulation reads.
   **The fixture that would prove either now exists, and it fails.** Recording 300 pinned ticks with
   a modal opened at tick 60 and replaying it: a quiet session and a fade both check 301 ticks with
   no mismatch and 0 ms drift, while the inventory, a dialogue, the main menu, found-object, the
   holomap and a slide all report their first hash mismatch at **tick 61**, the first digest after
   the modal, at 16 ms of drift and repeating exactly across runs *(measured elsewhere)*. So this
   is deterministic rather than the wide-interval problem, and it is pre-existing: the same numbers
   come back from `bd64e680` with the files checked out and the tree rebuilt.

   Telemetry names the field, which is item 4 arguing its own case: the summary says tick 61, and
   the telemetry says `sim.carry` 4268109 against 4268125 -- `LastSimRefHR`, one 16 ms sub-step,
   with actor timers and then positions downstream of it at tick 62. **The replay comes out of the
   modal one step ahead of the recording.** A tick number is a place to look; a field and a delta
   are a lead.

   **The cause is where a command runs inside the tick, and it is not a clock problem at all.**
   Instrumented at both ends, printing the tick counter and the clock at the moment the command
   runs: both sides run it on the **same tick**, `s_ticks` 61, and from the **same function**,
   `Control_TickHook`. What differs is the position inside that function. The recording runs it from
   `control_run_exec_at`, which sits *below* the tick's `Timer_FixedDtAdvance`; the replay ran it
   from `Record_TickHook`, which is `Control_TickHook`'s first statement and therefore *above* that
   advance. Measured against each side's own tick-60 baseline, the command sees clock 1026 on the
   recording side and 1010 on the replay side *(measured elsewhere)*. **So it is one minted clock
   step out of position, not one tick.** Absolute clock values compare only within a pair, because
   `Timer_EnableFixedDt` seeds the virtual clock from the host clock and the seed varies per
   process.

   A mint trace taken before that instrumentation read as "the modal runs at tick 60 recording and
   tick 59 replaying", and the two observations are the same fact seen from different sides: running
   above the advance puts the command's presents under the previous tick number. The tick-attributed
   reading is the one to distrust, because the thing being attributed is what moved.

   **"Any inline-working verb shows it" is false, and the arm has to be chosen more carefully than
   that.** On the `--exec-at` layout, `teleport actor 1`, `varcube 0 7` and `behaviour 2` all do
   their work inline, all move digest fields, and all replay clean; only `ui inventory` reproduces
   *(measured elsewhere)*. A one-step position error is visible only to a verb that **spends clock**
   inline, and a modal spends it because its inner loop presents and every present is a step. The
   control that makes this a fact rather than an absence: with command execution disabled entirely,
   `teleport` goes red at tick 61 while a quiet session stays clean, so the verb does move the
   digest and the arm can see it when it is not run at all.

   **And there are two defects, failing in opposite directions.** A command that arrives at the tick
   boundary replays a step early. A command that arrives **mid-frame** -- the console's own layout,
   where the record lands after that frame's poll -- replays a whole tick **late**: recorded at
   `s_ticks` 155, replayed at 156, reported as a consistency failure at tick 155 with 0 ms of drift
   *(measured elsewhere)*. The console cannot be driven headlessly, so that was measured through the
   control socket, which runs a command from the present path and so lands mid-frame in the same
   way. **The two layouts are separated by which verbs can see them**: any digest-moving verb sees
   the mid-frame one, and only a clock-spending verb sees the tick-boundary one. `varcube` is clean
   on the first layout and red on the second, which is the cleanest demonstration that they are two
   faults and not one.

   `cube 154` stays clean throughout, and the reason is still the one the fade first suggested:
   `cube` sets `NewCube`, whose work happens at the top of the next main-loop iteration
   ([PERSO.CPP:525](../../SOURCES/PERSO.CPP#L525)), so a command out of position is re-synchronised
   to a tick boundary before it does anything.

   Two earlier readings died before this one, both plausible and both cheap to reach. It is not the
   `ui` capture verbs, though they save a PNG and `MenuInventory` carries a capture-only budget
   extension: a `slide` is not a capture verb and behaves identically. And it is not the missing
   `SaveTimer` bracket, which is a genuine asymmetry worth knowing about on its own -- `MenuInventory`
   is entered bracketed from the player path and unbracketed from the console, and its own
   `RestoreTimer` is a no-op behind `if (CmptMemoTimerRef)` -- because the slide command *does*
   bracket its modal and diverges just the same *(measured elsewhere)*.

   **The mechanism made a prediction and the field confirmed it.** A player-opened modal has no
   console command behind it, so on this mechanism it should be immune; a player-opened inventory,
   item use and selection included, replays correctly. A mechanism that predicts an independent
   observation is worth more than the trace alone.

   **Two limits keep the headline smaller than it wants to be.** Every modal above is opened by a
   console verb, because a player-path modal cannot be driven headlessly -- the inventory opens on
   an input the driver can supply and closes on `MyKey`, which the key-hold path does not reach --
   so nothing here is a claim about playing with the inventory: it is a claim about a recording that
   opens a modal *through a console verb*, which is also what the mechanism above says it is. And the slide row exists only because a
   loose end of item 10 was fixed: that wait cannot terminate under a pinned clock on main, so there
   was nothing there to replay before, and the fix turned a hang into a divergence.

   This is not an automation arm yet, and should not become one until the cause is known: an arm
   that fails on main is a broken suite rather than a finding.
   Two things that work deliberately leaves behind, both wanting their own change: `FadeToBlack`
   pumps *and* presents each iteration, so it mints 32 ms of clock per iteration rather than 16 and
   renders half the frames it should -- correct in duration once paced, wrong in smoothness, and
   fixing it moves the clock sequence and so every digest. And a replay does not pace, which is
   right for a verification replay and wrong for a player watching one through `rec play`, who gets
   the racing that recording used to have. That one needs a policy for telling the two apart.
7. ~~**Land the loose-clock branch**, once 2 guards it.~~ **Done**, #625 (`32a8db9f`): the sub-step
   carry, the audio gate, the hero's animation anchor, the digest instrumentation and the guard.
   The pinned step is no longer masking those four; what it still masks is item 6.
8. **The `T_RecPending` struct.** Before the recorder gains its next option, not after.
9. **Store the analog block on change rather than on non-zero.** A format-layer fix worth its own
   line because of the measurement behind it: one stuck axis accounted for 92% of a real
   contributed recording. Cheap, and it should precede any work sized against how large recordings
   currently are.
10. **Step A of the engine-tick ladder deadlocks as specified, and that is measured.**
    [ENGINE_RENDER_SPLIT_RESEARCH.md](ENGINE_RENDER_SPLIT_RESEARCH.md) prices step A as small and
    behaviour-neutral -- "one entry point advances the game clock; presents never do" -- and names
    three deletions as its output. Built and driven, it is not a consolidation. It is a hang.

    The experiment is one binary with an env-gated branch in `Timer_FixedDtPresent` that skips the
    mint, arm and control differing by nothing else. Under `--fixed-dt 16 --headless --load` with
    `--exec-at 60 "ui inventory"`, the control exits 0 and the arm exits 124 at the 60-second
    timeout *(measured elsewhere)*.

    The site is `OpenInventory`'s box-opening animation
    ([INVENT.CPP:901](../../SOURCES/INVENT.CPP#L901)). It runs `while (x1 != INV_END_X)`, where
    `x1` comes from `BoundRegleTrois` over `TimerRefHR - savetimer`, so **the loop terminates when
    the game clock has moved 300 ms and on no other condition**. It does not call
    `Timer_FixedDtPump`, it polls no input, and the tick hook is not reachable from inside it. Under
    a pinned clock the only thing that moves the clock in that loop is its own `BoxUpdate`. Take the
    present's mint away and the exit condition can never become true.

    **The blast radius is bounded from both sides, and neither side is "the modals hang".** Ten
    surfaces driven twice each under the same arm -- inventory, holomap, holoplan, the main menu,
    options, display, config, the slideshow, a dialogue and found-object -- and only the inventory
    wedges. **One confirmed hang out of ten** *(measured elsewhere)*. Statically, 29 loops across `SOURCES` and `LIB386` contain both a present
    and a read of `TimerRefHR` or `TimerSystemHR`, brace-matched to 400 lines and a floor for a
    second reason as well -- **a present under a condition is not a clock source, and the scan
    counted one anyway**. `GameOver`'s zoom loop reaches its only `BoxUpdate` through a body-display
    call and a clip test, so a fully clipped body leaves it with no clock at all, which is the same
    defect as the wait below it that the scan did catch. Treat the numbers as a floor produced by an
    instrument that is known to miss, not as a census;
    exactly one of them calls `Timer_FixedDtPump`, and of the other 28, eight have no input poll in
    the body either, which makes the clock their only exit condition
    ([CONFIG.CPP:833](../../SOURCES/CONFIG.CPP#L833) and :1157,
    [CREDITS.CPP:358](../../SOURCES/CREDITS.CPP#L358),
    [GAMEMENU.CPP:1218](../../SOURCES/GAMEMENU.CPP#L1218) and :3602,
    [HOLOPLAN.CPP:861](../../SOURCES/HOLOPLAN.CPP#L861),
    [INVENT.CPP:901](../../SOURCES/INVENT.CPP#L901) and :2279) *(measured elsewhere)*. The purest
    of them is `INVENT.CPP:2279`, `while (TimerRefHR < savetimer + 10 * 20) ManageTime();`, whose
    present is hoisted above the loop so the body does not even mint. Those seven are the same
    shape, not seven more confirmed hangs -- and two of them turn out to hang already, on main,
    which item 11 carries because the cause is item 11's rather than this one's.

    **Why the other nine survive is the part that sharpens the rule.** Attributed by site on the
    control arm, the surviving modals mint 39 to 60 steps in a tick and every one of them is a
    poll-driven loop that presents about once per iteration and exits on a key: `DoGameMenu`,
    `MenuConfig`, `SpeakAnimation`, `DoFoundObj`, `HoloGlobe`, `HoloPlan` *(measured elsewhere)*.
    For those, "a present is a tick" is approximately right, and taking the mint away costs them
    smoothness rather than termination. **The heuristic is not wrong by some factor across the
    board; it is right at every poll-driven modal and wrong at exactly two shapes**: a draw loop
    that presents per drawn element, which is `DrawInventoryScreen` at 35 presents in one pass over
    the inventory slots, and a wait loop that pumps and presents on the same iteration, which is
    every `AMBIANCE` fade at two mints a pass. Naming the two shapes is more useful than naming a
    range, because a shape can be searched for.

    **The four policies do collapse, and the collapse is not in `TIMER.CPP`.** One call that mints a
    step per loop iteration, whoever's loop it is, retires `Timer_FixedDtPresent`,
    `Timer_FixedDtOverlayPresent` and the `FixedDtSkipPresent` flag together, because all three
    exist only to arbitrate a present that should not have been minting; `Timer_FixedDtPump` and
    `Timer_FixedDtAdvance` become the same call, and what survives is `FixedDtTicking`, which is
    shared state rather than a policy. But no site except `MainLoop` currently knows where an
    iteration boundary is -- 29 loops, one `Timer_FixedDtPump` call between them -- so the collapse
    has to be written into the loop bodies. That is step B. **The deletion half of step A is not
    blocked by step B; it is step B** *(measured elsewhere)*. Until then the minimum stable set is
    all four: drop `Timer_FixedDtOverlayPresent` and the console double-clock returns, drop
    `Timer_FixedDtPresent` and `OpenInventory` deadlocks.

    **One constraint on that collapse belongs to the recorder, and it is the reason this item sits
    in this document.** A collapsed mint must not also collapse *a step of clock was minted* with
    *a simulation tick happened*. `Record_TickHook` is called from `Control_TickHook`
    ([CONTROL.CPP:1089](../../SOURCES/CONTROL.CPP#L1089)), which runs once per `MainLoop` iteration
    ([PERSO.CPP:585](../../SOURCES/PERSO.CPP#L585)), so the recorder's tick number and its per-tick
    digest are indexed on main-loop iterations specifically. If step B makes every modal iteration a
    tick, that index changes meaning and every existing recording's tick numbering moves under it --
    which is discovered, if it is not designed for, at the point where all the recordings stop
    matching at once. Two concepts, one of which the recorder counts and hashes.

    **So step B is not after step A, it is inside it.** The modal loops are load-bearing on
    present-mints rather than inconvenienced by it, and no entry point can stop presents minting
    until those loops have a clock source that is not the present. The ladder's own ordering has
    them the other way round. What survives of step A alone is the single mint point, which #630
    has already done.

    **And the same measurement prices the modal draw, which is a perturbation finding rather than
    an architecture one.** One main-loop tick mints 1 step idle, 15 across a cube change, 63 in the
    main menu, 64 in the inventory and 83 in the holomap; the inventory's 64 decompose as 20 for the
    box-opening loop above, 40 for `DrawOneInventory`'s `BoxUpdate` -- of which 35 are
    `DrawInventoryScreen` walking the inventory slots for one draw of a static grid -- and 4
    elsewhere. Under a recording the pacer sleeps every one of them: 300 paced ticks cost 4957,
    4955 and 4962 ms with no modal against 5987, 5903 and 5958 ms with the inventory, a delta of
    ~991 ms against 1008 ms predicted from the mint count *(measured elsewhere)*. **That is the
    console double-clock again and an order of magnitude worse**, and unlike the console it is not
    a bug in one caller: it is what "a present is a tick" costs when a screen draws itself in
    pieces.

    **One note on reading this item against the pin.** Its subject is a commit that landed after
    `c00a0406`: the single mint point arrives with #630, and at the pin `FixedDtNow +=` appears
    three times, at TIMER.CPP:144, :167 and :175. The prose here describes the merged code and the
    line numbers below are the pinned ones, so a reader who follows them to check "one place where
    virtual time is created" sees it contradicted. This is the one item in the document whose
    subject postdates the pin, and it is called out rather than quietly repinned.

    The policy inventory that argument rests on, at the pin: `Timer_FixedDtAdvance` mints and then
    sets `FixedDtSkipPresent` ([TIMER.CPP:43](../../LIB386/SYSTEM/TIMER.CPP#L43), set at
    [:149](../../LIB386/SYSTEM/TIMER.CPP#L149)) so the render that follows is free;
    `Timer_FixedDtPresent` mints unless that free present is owed or an overlay has claimed it
    ([:155](../../LIB386/SYSTEM/TIMER.CPP#L155), the overlay claim at :160, the owed present at
    :164, the mint at :167); `Timer_FixedDtPump` mints unconditionally, because a non-presenting
    wait owns every iteration; and `Timer_FixedDtOverlayPresent` is a fourth answer. Whether those
    four can collapse into one is still open, but it is now a question about what replaces the
    present as a clock source, not about tidying four functions into one.
11. **The loose-clock fade hang.** A loose-clock recording hangs at the first fade after a scene
    change, exit 124, reproducing on main independently of any branch. Measured against three
    controls, all `--headless` at cube 154: loose without `--record` exits 0, pinned with `--record`
    exits 0, loose with `--record` but no cube change exits 0, and only the fourth combination
    wedges *(measured elsewhere)*. So the recorder names it and the scene change names the site. The
    loop is `FadeToPalAndSamples` ([AMBIANCE.CPP:685](../../SOURCES/AMBIANCE.CPP#L685)), identified
    from a stack rather than a read, and the recorder's own comment predicted it
    ([RECORD.CPP:2340](../../SOURCES/RECORD.CPP#L2340)): it pumps and never polls, so a clock held
    at the last poll never lets the fade finish.

    **Two answers suggest themselves here and both are wrong, which is worth spelling out because
    each is reached by a plausible route.** The first: the quantisation is what makes a loose replay
    reproduce, so removing it inside these loops must cost reproduction -- a circular bind, and a
    hard floor under the whole loose-clock effort. The second: it costs nothing, because every one
    of these fade loops runs inside `SaveTimer()`/`RestoreTimer()`
    ([AMBIANCE.CPP:688 and :716](../../SOURCES/AMBIANCE.CPP#L688)) and `RestoreTimer` assigns
    `TimerRefHR = MemoTimerRefHR` ([TIMER.CPP:80](../../LIB386/SYSTEM/TIMER.CPP#L80)), discarding
    whatever the loop did to the clock.

    The bracket is real and the second answer stops one step short of it. Telemetry named the leak;
    no amount of reading the bracket would have. **`RestoreTimer` rewinds `TimerRefHR` and does not rewind
    `LastTime`**, which is the reading `ManageTime` banks the next delta against:
    `TimerRefHR += TimerSystemHR - LastTime` ([TIMER.CPP:277](../../LIB386/SYSTEM/TIMER.CPP#L277)).
    So a wait that ran a few milliseconds longer on one end than the other puts those milliseconds
    into the game clock *after* the rewind, and a few milliseconds is enough for
    `Timer_PlanSimSteps` to plan one extra sub-step. Reported as `sim.carry` 16 ms apart and one
    actor 32 units apart -- exactly one sub-step -- at the first tick after the scene change
    *(measured elsewhere)*.

    The lesson under it is worth more than the mechanism: **a rewind that restores one of a pair of
    coupled variables is not a rewind.** `TimerRefHR` is the clock the recorder compares, so
    restoring it looks like restoring the clock; `LastTime` is the clock's own memory of where it
    was, and nothing restores that.

    The shape that follows from the leak is to mint a **fixed** step per wait iteration -- the 16 ms
    `--fixed-dt` has been handing these same loops all along, which is why the pinned path never had
    this -- and sleep out the real time it stands for, so both ends run the same iteration count and
    leave the same reading behind. Merged as #635, with the two fixes it reported and did not
    carry following in #636 (`8b34304c`).

    **What that trades is frames, not duration, and it is the same trade the pinned path already
    pays.** A recorded fade ramps in 13 steps whatever the display could draw, where the same fade
    unrecorded ramps in as many as the frame rate allows -- 47 under the dummy driver -- while
    duration is unchanged at 1.22 s against a 1.21 s control *(measured elsewhere)*. So the honest
    statement is "the same duration, a coarser ramp", which is word for word what
    [RECORDING.md](../RECORDING.md) already says about the pinned clock's pacing. The loose path does
    not escape a cost the pinned path pays; it pays the same one.

    **And every measurement of it so far has gone through the console `cube` verb, which is the
    documented quiet path.** [plan/RECORDING_RESEARCH.md](RECORDING_RESEARCH.md) records that the
    verb is the one route leaving `FlagChgCube` zero and so skipping the `SaveTimer` lock, "which
    made it the quiet path to have built a test on".

    A risk found by reading sits nearby and **has not been shown to fire anywhere**. The pace anchor
    is taken at the first wait step and reset at the next input poll, so two wait loops sharing one
    anchor with no poll between them would leave the second finding its targets already past. Two
    candidate sites have been proposed and neither holds up. A scene transition was suggested on the
    strength of the `FlagChgCube` line above, but that line is about the `SaveTimer` lock and says
    nothing about which fades run: the fade gate in `DISKFUNC.CPP` is
    `!FlagLoadGame AND (!FlagDrawHorizon OR CubeMode + LastCubeMode != 2)`, a different predicate.
    `TM_PLAY_ACF` ([GERETRAK.CPP:227](../../SOURCES/GERETRAK.CPP#L227)) has the right shape at first
    reading -- `SaveTimer`, a fade to black, an arbitrarily long video, `RestoreTimer` -- but
    `PlayAcf` polls every frame inside its pacing loop
    ([PLAYACF.CPP:590](../../SOURCES/PLAYACF.CPP#L590)), so the anchor is reset there too.

    So the risk is **unconfirmed, unlocated, and now negatively instrumented**, which is a stronger
    statement than either candidate site would have supported. After two sites named by reading both
    dissolved on a second read, the condition itself was instrumented instead: report each wait
    step's number and whether it slept, then drive varied paths and look for a step past the ramp
    length or one that did not sleep. Neither appears. Five scene changes produced **seven** separate
    wait runs -- so two fades do happen on some transitions, and the shape is real -- and every run
    restarted at step 1, meaning a poll intervened every time *(measured elsewhere)*.

    That is the right move when candidate sites keep dissolving: **stop naming places the condition
    might hold and detect the condition.** A third dead site would have said nothing; an instrument
    that would have seen it and did not is a bound.

    **The wedge is closed and the rate is not**, and the two should not be reported together. The
    control is unambiguous, and it covers three paths rather than one *(measured elsewhere)*: eight
    recordings across a scene change wedge 8 of 8 without the fix and 0 of 8 with it; a from-boot
    loose recording hits the 90 s cap 3 of 3 without it and exits 0 in 3.5 s with it; and the demo
    reel at cube 193 goes from a 199.6 s wedge to exiting 0 in 9.1 s, against 9.3 s unrecorded. Two
    of those three were simply unrecordable before. What follows the wedge is a separate question. Of those eight, 6 reproduce -- with
    no before-figure to compare against, since before the fix there was nothing to replay.

    **The quiet-scene arms are noise against noise and must not be read as an improvement.** They
    measure 1 of 8 before and 5 of 8 after, which looks like a large gain and is not one: the hook
    does not fire at all without a scene change, traced at zero calls in both a quiet recording and
    its replay, so those are two samples of one unchanged process. [RECORDING.md](../RECORDING.md)'s
    long-standing 3 of 8 sits between them. The honest reading is that **the interval is wide at
    K=8**, which is also the right caution on the 6 of 8 above.

    So the floor under dropping the pinned step has moved rather than gone. A loose recording can
    now cross a fade; whether it reproduces afterwards is a separate question with a separate cause,
    named above: the boot `ChangeCube` seed. Measured against that fix at K=20 with three replays
    each, the disagreement column reads 4 of 20 before and 1 of 20 after, Fisher two-sided p = 0.34
    -- noise, and necessarily so, because `Timer_FixedDtPump` is called **zero** times in a quiet
    recording and zero times in its replay *(measured elsewhere)*. The fix cannot move a path it does
    not run on. That is a clean separation of two problems that had been read as one, and it is worth
    more than a partial result on either. The rate half is fixed against its own cause, merged as
    #637 (`952e77b3`) and #638 (`51fe3890`).

    **Read the scope of that with care, because the figures sound wider than they go.** Every
    measurement behind those two -- 4 of 12 to 10 of 12 reproduced, 5 of 12 to zero on the
    disagreement column, 15 of 15 to 1 of 14 under the forced hold -- is the `--load` path. From
    boot with no `--load` the seed field is never read and does not need to be: by the time cube 0
    loads, a replay is already taking its clock from the file, so both ends reach the seed on the
    same reading, at 8 of 8 seeds equal *(measured elsewhere)*. **That path reproduces 1 clean of 8,
    for reasons of its own, and nothing above touches it.** So "a loose recording reproduces" is now
    a claim about `--load` rather than about recording generally, and the from-boot rate is the open
    item those figures can be misread as having closed.

    **Carry the framing with the figure, because the figure alone invites the wrong reading.** The
    two forms are inverted in the trace, which is ordering rather than inference: on `--load` the
    seed hook fires before the recorder has read anything, and from boot the first `ChangeCube`
    happens with the recording already being replayed, header read, bindings installed and the clock
    fed from the file *(measured elsewhere)*. So the from-boot 1 of 8 is a divergence on the path
    where **the recorder is already in full control**: everything it installs is installed, and the
    two ends still part. That makes it the same shape as the replay-disagreement column rather than
    a weaker version of the seed case -- something outside the file is moving, which is a bounded
    search -- and it is a strictly different open item from the one #637 closed.

    **Two loops of this class are still open on main, and they were found by looking for item 10's
    shape rather than this one's.** `GereArdoise`'s slate page-flip runs
    `while (TimerRefHR < savetimer + 10 * 20) ManageTime();` once per arrow
    ([INVENT.CPP:2261](../../SOURCES/INVENT.CPP#L2261) and
    [:2279](../../SOURCES/INVENT.CPP#L2279)), with the present that feeds the clock hoisted above
    the loop. Under `--fixed-dt` they cannot terminate, and the argument is complete rather than
    suggestive: `ManageTime` reads `FixedDtNow`, `FixedDtNow` moves only inside `FixedDtStep`, and
    `FixedDtStep` is reached only from the advance, the present and the pump, none of which a body
    whose only statement is `ManageTime()` can reach. Under a recorder-held loose clock they wedge
    for this item's reason exactly: the wait hook that #635 introduced sits behind
    `Timer_FixedDtPump`, and #635 closed the wedge by adding pump calls to the loops that needed
    them. These two have no pump call, so they received neither half of that fix.

    **Not driven, and the reason is worth as much as the finding.** `useitem` does not open the
    slate: the switch runs only after `MenuInventory` returns from an inventory press, and the
    page-flip additionally needs a second slate page, which no console verb sets. Four instrumented
    attempts across two corpus saves never entered `GereArdoise`, at zero modal presents recorded
    *(measured elsewhere)*. So the mechanism is proven by reading and the surface is not reproduced,
    which is the honest pair to report -- and the way out is a host test that runs the loop's shape
    under an armed clock, which proves the mechanism without needing the surface at all. **A
    complete argument from the source plus a test of the shape is worth more than a driven
    reproduction here**, because the surface is unreachable by every driver the project has.

12. **Run a replayed command where the recording ran it.** **Done**, #644 (`8459d94b`), with all
    twelve arms clean and the fix validated by disabling execution outright. The cause found under
    item 6, and two
    defects rather than one. A command recorded at the tick boundary replays one minted clock step
    early, because the replay's drain sits above the tick's advance and the recording's execution
    point sits below it. A command recorded mid-frame replays a whole tick late. They fail in
    opposite directions and are seen by different verbs, so an arm that covers one says nothing
    about the other.

    The fix is a position in the frame and needs no format change: **the readers stage and never
    execute**, and each drain runs what is staged from the point the recording ran it -- one above
    `control_run_exec_at` for the tick-boundary layout, one at the tail of the poll hook after the
    poll's own record has been consumed, for the mid-frame layout.

    Two limits belong with it rather than after it. The drain on the unarmed path is reasoned rather
    than measured, since a console-started `rec play` has no headless fixture. And the two drains
    cannot currently be separated by experiment: with the tick-boundary drain disabled the poll
    drain runs the command one poll later in the same tick, and around a headless modal every poll
    record carries the same input, so nothing observes the difference. It is kept because it is the
    position the recording used, which is an argument and not a measurement.

    **The corpus contains both layouts and exercises neither, which is why this sat unnoticed.** Of
    25 recordings kept on one machine, 16 carry at least one command and 9 carry none, and the split
    by layout is total with no file mixing the two: 7 harness files hold 45 tick-boundary commands,
    and 9 player sessions hold 16 mid-frame ones. Censused, **not one of the 61 can show either
    defect** *(measured elsewhere)*. The tick-boundary error is one minted clock step, and the
    harness commands are `key`, `skipmodals`, `behaviour` -- none of which spends a step -- plus
    `load`, which is deferred to the next iteration exactly as `cube` is. The mid-frame error is a
    whole tick, and the player commands are `exit` nine times, `help` once and six lines of prose
    typed as notes: inert or terminal to a one.

    A corpus that contains the case without exercising it looks exactly like a corpus that covers
    it, and counting files -- or even counting commands -- would have said this was covered. It also
    predicts the sweep: a before-and-after over all 25 moves **no verdict in either direction**,
    which is the corpus reporting that it never exercised the fault rather than the fix doing
    nothing.

    **A recorded `exit` is the reason the verdict had to move in the same change.** Running a command
    where the session ran it means a recorded `exit` ends the replay there, and nine of the corpus's
    mid-frame commands are `exit`; four replays lose their summary line as a direct result. Printing
    the verdict from every exit rather than only from the path that runs out of stream is therefore
    part of the fix and not scope creep -- without it the change quietly removes the verdict from
    the commonest shape a player records.

    It landed ahead of item 6's oracle half, because a consistency field added first would have
    spent its bytes measuring this.

Items 2 and 7 landed in #625 while this was being written and are struck through rather than
removed, so the ordering argument stays readable. Of what is left, items 1, 3, 4, 5, 8 and 9 are
small and independent. Item 6's pacing half merged as #630 while this was being written; its oracle
half is still open; **item 12 came first**, merged as #644 (`8459d94b`), because a consistency
field added before the
command position is fixed would spend its bytes measuring that. Item 10 is the one this
review was slowest to arrive at and least sure of the scope of, and its measurement half landed in
#641 (`01ccb118`). Read it together with 6, since 6
built the part of 10 that is already done. **Item 11 bounds a campaign rather than a feature**, and is
claimed with a fix measured and one question outstanding.

## Withdrawn during this review

Recorded so they are not re-derived. All came from replay arms that omitted `--load`, on a base
predating PR #616, where that case diverged instead of refusing.

| Figure | Status |
|---|---|
| A constant 224 ms replay clock offset | Does not reproduce at `c00a0406` |
| Audio changes the simulation: 843 of 2851 ticks | Withdrawn, unreliable |
| Optimisation level changes the simulation: 329 of 2932 ticks | Withdrawn, unreliable |
| macOS/ARM `cam.beta` differing by ~0.7 degrees | **Re-run, and survives.** Promoted to the portability section above |
| "The `TimerRefHR` jump breaks replay" | False; the replay reproduces it, drift 0 |

That fourth row is the table's own control. Four figures came off one broken arm; three did not
survive re-measurement and one did, unchanged. A withdrawal says a number was unsupported, not that
it was wrong, and re-running is the only thing that tells those apart.

Audio does still branch the simulation -- that is established independently in
[RECORDING.md](../RECORDING.md) from the ambience `IsSamplePlaying` work, and the header carries
`mode.audio` because of it. What is withdrawn is the figure, not the phenomenon.

One note on how this table was nearly undermined by the document that contains it. An early draft
argued for the build-identity lines *because* the optimisation-level figure showed builds diverging
-- four hundred lines above this table, in a review whose opening section is that a tool producing
plausible wrong answers is a design finding. The pull toward a dead but convenient number survived
knowing it was dead. That is worth leaving visible rather than quietly fixing, because it is the
same failure the recorder is being asked to protect against, and nothing about knowing the argument
makes anyone immune to it. The general collection of these, with the engine-wide instances they
turned up, is in [BUG_HUNTING.md](../BUG_HUNTING.md) under "Oracle discipline".

A second one, of a different shape, and it is about this document rather than about the recorder. A
finding offered late in the review named an existing consumer of the rewinding clock: a corpus of
state dumps ordered by sorting on `TimerRefHR`. It was specific, plausible, and did not survive
opening the directory -- those files are one snapshot per save rather than a sequence, and their
README drops `timer_ref_hr` as run-specific. It had come from a project note *about* the tree rather
than from the tree, and the note was stale. Which is the reflexive warning worth ending on: **a
review is itself a note about the tree, and this one will age into exactly the artefact that
misled.** That is the argument for the convention this document follows -- every claim about the
source carries a file and a line so it can be re-checked in seconds, every measurement carries its
basis, and the state of every branch is given rather than assumed. Treat the line numbers as "look
here", not as facts.

## Reproduce

The three things this review asks for and does not answer.

```bash
# 1. The passivity arm the fixture does not have. Same session, recorder on and off,
#    NO --fixed-dt, and compared on SPEED rather than on state: under a loose clock the
#    two runs legitimately reach different states, so a state diff is flaky by
#    construction and gets "fixed" by pinning the step, which is what it exists to rule
#    out. Assert wall-vs-game ratio, control against record, within ~10%.
ctl --load "$LBA2_TEST_SAVE" --exec-at 5 "input seq ..." --tick 600 --exit
ctl --load "$LBA2_TEST_SAVE" --exec-at 5 "input seq ..." --record probe.rec \
    --tick 600 --exit

# 2. The modal gap, which is a mechanism with no repro. The pacer runs from the tick
#    hook; the clock advances on presents. A fixture that opens a fade, a menu or a
#    dialogue while recording is what would show whether the gap costs anything real.
#    Every existing arm is a walking scene with no modal in it.

# 3. Before trusting any replay-derived measurement: prove the arm can fail. Run it
#    against a recording it should refuse, and require the refusal by name. A replay
#    that reports a tick when its preconditions were already known broken is what
#    produced every row in the withdrawn table above -- and, per the mode-line case,
#    still does on main.
```

## Related

- [BUG_HUNTING.md](../BUG_HUNTING.md) -- "Oracle discipline", where this review's general lessons
  about confident wrong answers live, with the instances from across the engine
- [RECORDING.md](../RECORDING.md) -- how to use it, and the limits as they stand
- [plan/RECORDING_RESEARCH.md](RECORDING_RESEARCH.md) -- the design work and what was measured
- [plan/ENGINE_RENDER_SPLIT_RESEARCH.md](ENGINE_RENDER_SPLIT_RESEARCH.md) -- why the observer had to
  build a clock; its step A row now reads as not separable from step B
- [plan/ENGINE_TICK_POLICY_SURVEY.md](ENGINE_TICK_POLICY_SURVEY.md) -- the four mint policies driven
  and measured, and the deadlock that prices step A
- [plan/DIGEST_MEMBERSHIP.md](DIGEST_MEMBERSHIP.md) -- the membership rule as built: the four
  classes, what each field is and why, and the negative results
- [TIMING.md](../TIMING.md), [MOVEMENT_FRAMERATE.md](../MOVEMENT_FRAMERATE.md) -- the clock the
  recorder pins
- [BIT_EXACTNESS.md](../BIT_EXACTNESS.md) -- where the RNG split decision belongs
