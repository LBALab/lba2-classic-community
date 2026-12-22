# Engine architecture — overview and roadmap

> **Status: living index (v0).** Entry point for the architecture-understanding effort.
> This is groundwork: *understanding first, no engine changes yet.* Truth hierarchy:
> code > this document > external sources.

## North-star: one engine, two games

The LBA1 community source (`lba1-classic`, Relentless, 1994) and this repo (LBA2, 1997 +
community port) share the Adeline lineage — same `LIB386/`+`SOURCES/` layout, same HQR
format, same Life/Track script model. The long-term prospect is to understand the engine
well enough that **LBA1 content could run on the lba2cc engine**. That port is not the
immediate work; the immediate work is the *understanding* that would make it tractable —
and which pays off now by telling us where to draw module boundaries (engine/game
separation, strangler-fig). Architecture is the lever; comprehension is the fulcrum. The
concrete cost of that port is assessed in [LBA1_PORTING_SURFACE.md](LBA1_PORTING_SURFACE.md).

## The three axes

The engine is mapped along three orthogonal axes. Read them together — the payoff is the
convergence.

| Axis | Doc | Question it answers |
|---|---|---|
| **Structure** | [ARCHITECTURE_GLOBALS.md](ARCHITECTURE_GLOBALS.md) | Which domain owns which of the ~200 globals? Where is the shared-state bus? |
| **Layer** | [ENGINE_GAME_SEAM.md](ENGINE_GAME_SEAM.md) | What is engine vs game vs platform? (validated against the LBA1 source) |
| **Time** | [LIFECYCLES.md](LIFECYCLES.md) | When is state created, mutated, destroyed? (main loop, `ChangeCube`) |

Underneath all three sits the **data contract** the engine reads:
[ENGINE_FILE_FORMATS.md](ENGINE_FILE_FORMATS.md) specs the on-disk formats (HQR, LZ, 3D body,
animation, sprite, samples, XMIDI, the XCF cinematic codec) at engine altitude, each with its
cross-title (LBA1/TC/LBA2) version timeline.

**The convergence is the signal.** The same small set of things surfaces on all three axes:
`ListObjet`, `CubeMode`, `Comportement`, `ChangeCube`, and the Life/Track script VM. They
are simultaneously the shared-bus offenders (structure), the engine/game membrane and
mode switches (layer), and the lifecycle pivots (time). Where the axes agree is where the
architecture actually lives — and where the first boundaries should be drawn.

## The eight domains and their deeper docs

Each domain in the structural map has a layer tag and, often, an existing subsystem doc
that goes deeper. This table is the map-of-maps.

| Domain | Layer | Deeper references |
|---|---|---|
| Gameplay / simulation | Game on engine substrate | [IMPACT_SCRIPTS.md](IMPACT_SCRIPTS.md), [LBA_EDITOR.md](LBA_EDITOR.md), [GLOSSARY.md](GLOSSARY.md) |
| Rendering | Engine | [CAMERA_INTERNALS.md](CAMERA_INTERNALS.md), [SPRITES.md](SPRITES.md), [GFX_OPTIONS.md](GFX_OPTIONS.md), [POLYREC.md](POLYREC.md) |
| World / cube transform | Engine | [SCENES.md](SCENES.md) |
| Resources / assets | Engine | [GAME_DATA.md](GAME_DATA.md), [ABI.md](ABI.md) |
| Audio | Engine + game scheduling | [AUDIO.md](AUDIO.md) |
| Platform / IO | Platform | [PLATFORM_ABSTRACTION.md](PLATFORM_ABSTRACTION.md), [PLATFORM.md](PLATFORM.md), [TIMING.md](TIMING.md), [CONFIG.md](CONFIG.md), [CONTROL.md](CONTROL.md) |
| UI / text | Engine machinery + game content | [MENU.md](MENU.md), [GLOSSARY.md](GLOSSARY.md) |
| Orchestration / lifecycle | Engine framework | [LIFECYCLES.md](LIFECYCLES.md), [SAVEGAME.md](SAVEGAME.md), [TIMING.md](TIMING.md) |

## The engine/game membrane: the script VM

The single most important seam. The engine runs a fixed main loop; the *game* is Life
scripts (behaviour AI, dispatched at main-loop step 6, `DoLife`) and Track scripts
(pathing, step 3, `DoTrack`), plus assets. `GERELIFE`/`GERETRAK`/`FUNC` implement the VM
and are present in all three Adeline trees. LBA1 uses the same VM (confirmed), so this
interface is what lets its content run here. Detailed API spec:
**[ENGINE_GAME_INTERFACE.md](ENGINE_GAME_INTERFACE.md)**.

## Gaps — what's mapped, what's left

1. **The engine↔game interface spec** — *mapped:* [ENGINE_GAME_INTERFACE.md](ENGINE_GAME_INTERFACE.md).
   The Life/Track bytecode VM: opcode tables, the `switch`-on-cursor dispatch (*not* the
   `EXTFUNC`/`PTRFUNC` tables — those turned out to be engine-internal / editor tooling),
   the syscall surface, and script-variable storage. The keystone for LBA1 portability.
2. **The LBA1 ↔ LBA2 porting surface** — *mapped:* [LBA1_PORTING_SURFACE.md](LBA1_PORTING_SURFACE.md).
   Per-subsystem compatible/shim/different verdicts. Headline: the engine is a strict
   superset, so hosting LBA1 is format transcoders + a script opcode-remap + integrating
   GPLv2 FLA/MIDI decoders (lba-midi-play, twin-e) — not re-architecting.
3. **The call-graph / data-flow axis** — *not yet mapped.* Who mutates the shared-bus
   offenders, and from where. The fourth axis; lives only in the code and the
   codebase-memory graph (weak on exactly this — sparse function→function edges).

## Strangler-fig roadmap (understanding → action, later)

When the maps are solid enough to act on, the order the three axes agree on:

1. **Keystone: the script VM facade** — the engine/game interface. Highest leverage;
   aligns with the Life/Track tooling thread (#181).
2. **First structural target: World / cube transform** — it dominates the shared-bus
   offender list, and `ChangeCube`'s phases give the exact sequence a facade must preserve.
3. **Platform: SDK boundary implemented** — [the PAL](PLATFORM_ABSTRACTION.md) owns host resources behind a C-compatible contract, with SDL3 for desktop/Android, SDL2 for desktop, and a null backend for SDK-free offscreen presentation. AIL remains the sibling audio boundary; frontend-owned frame stepping is separate work.

Each step is a facade drawn *over* frozen code, proven behaviour-identical against the
polyrec/projrec harnesses before the next. No rewrite.

## The rings and the core

The rings, the core and the platform tiers below follow from the principles in
[PRINCIPLES.md](PRINCIPLES.md). When a case comes up that no rule covers, reason from those.

![Four nested rings: inner core (the game) inside outer core (the platform) inside Shell inside Experimental; the Auto camera is in Shell, and features such as HD and LBA1 move inward](images/rings.svg)

Settings grow in two rings around the core, Shell inside Experimental. **Original**, the game
as a 1997 player met it, is not a ring but the reference: every setting the port added at its
value from before (`SETTING_BEFORE` in [SOURCES/SETTINGS.H](../SOURCES/SETTINGS.H)). The core's
own settings, which the port needs to run on today's machines (the window, the fixed timestep,
the mouse confine), have none. Original stays reachable: with the settings off the game plays as
the original, and a change that breaks that is a regression, whichever ring it came from.

A ring says how far along a feature is, and nothing else. **Shell** is what the port stands
behind: features that are tested and that we fix when they break, on by default or not.
**Experimental** is anything else, and comes out without ceremony. A ring says nothing of the
default: the exterior and interior views are on by default because HD needs them, and are
Experimental with it, while the Auto camera is in Shell and off by default.

Whether a setting changes the game's rules is a property of its own, not a ring: Quake III
marks such a variable with a flag, `CVAR_CHEAT`, wherever it sits
([q_shared.h](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/q_shared.h)).
Here a setting that changes play is recorded, so a replay plays it as it was played, and the
replay digest checks the rest: its world hash is what the game holds, its view hash the camera,
and the same inputs giving the same world hash is the same game. The menu keeps each setting's
ring, whether it changes play and the feature it belongs to in one table (`kFields` in
[SOURCES/OPTIONS/OPTIONS_SETTINGS.CPP](../SOURCES/OPTIONS/OPTIONS_SETTINGS.CPP)), which
`scripts/ci/check-settings-fields.py` holds to the settings tables.

The Auto camera's settings, which change how the game is seen and not what happens in it, are
held to that by two fixtures, and the one door between seeing and playing is the original
game's own reading of what is on screen: the lightning spell
and a life-script condition act on the actors that were drawn, so a resolution or a camera can
change them. The Decision
[a-camera-setting-is-watched-not-played.md](knowledge/decisions/a-camera-setting-is-watched-not-played.md)
has the contracts and the Quirk
[the-game-counts-what-is-on-screen.md](knowledge/quirks/the-game-counts-what-is-on-screen.md)
the measurement. Read the Decision before a change that lets a setting reach the simulation.

### The core

Under the rings sits the core: what everything else is built on and cannot route around. The
test is whether changing it could break a save, a recording, a fork or a mod. The core is not
the same as Original. Original is the 1997 game, the reference the core is measured against;
the core is what has to hold still so others can build on it.

- **Inner core, the game.** Its rules, which the world hash measures, the save format and the
  game data formats. Held to its oracle: the ASM, the retail release, the savegame corpus. It
  changes only by a Decision, and a rule departs from the original only as a retail fix with
  its own switch ([the retail-fix Decision](knowledge/decisions/a-retail-fix-is-a-switch-under-one-row.md)).
- **Outer core, the platform.** The [PAL](PLATFORM_ABSTRACTION.md) contract, console output,
  recording and replay, the settings tables and the test harness. Each is a contract pinned
  by tests; it grows by adding and does not break. A second game on the engine would share it.

Some of the core is new, and some of the original is not core. The fixed 60 Hz step and the
retail fixes are inner core though the 1997 game had neither; Miles audio and the DOS video
modes were original and were replaced. The x86 ASM is the oracle, not part of the build.

### Moving inward

Dependencies point inward: an outer ring can come off without the inner ones noticing. The
care a change takes rises toward the centre. Experimental comes out without ceremony, Shell
needs evidence, and the core needs a Decision. Before 1.0 a feature the port adds starts in
Experimental: moving inward is one field in a PR, moving outward takes back what players were
told is settled.

Things move inward on evidence. The PR that moves one into Shell brings:

1. Measure what it changes, on the data players have.
2. With it off, nothing changes ([test_ring_off_is_gone.sh](../tests/automation/test_ring_off_is_gone.sh)).
3. With it on, a setting that does not change play keeps the world hash, apart from what the
   screen door lets through ([test_ring_watch_not_play.sh](../tests/automation/test_ring_watch_not_play.sh)).
   One that changes play, as a retail fix does, has its on arm recorded, not held to the hash.
   A setting that recordings do not carry needs only step 2.
4. Anything judged by feel gets a play test, read back from its trace.
5. The values that move in with it have kept their defaults for a release.

Going on by default is a step of its own, after Shell: it is what puts a switch in the Improved
preset, so what a new player gets changes. It takes a release in Shell, a play test on the
defaults as they are then, and the known defects a new player would meet settled first.

What moves inward is a choice a player makes, not every value behind it. A setting that belongs
to a feature, a tuning value or a part, is never further in than that feature, but may stay
further out: the Auto camera is in Shell with how the mouse and the stick drive it, while the
values that tune it stay Experimental, each moving in once it has stopped changing.

A switch that a feature needs on, as HD needs the exterior and interior views, retires instead
of moving in. It can go once its feature is in Shell and has shipped a release there, and a test
shows that on gives the value from before under the original's conditions: for the two views,
that at 640x480 they draw what the original drew. A recording made without its key still replays at the value
from before, so the reader keeps the key after the menu row goes.

A second game moves the same way: LBA1 work starts in Experimental, with its own inner core
on the shared outer core.

### Where it runs

Platforms are a second axis, not a ring: every platform runs the same core. Each is pinned to
one [PAL](PLATFORM_ABSTRACTION.md) backend: desktop on SDL3 (SDL2 is a build option), Android
on SDL3 only, Switch and Vita on SDL2, and headless automation on the null backend. What a
platform is promised depends on how often it is tested on hardware:

- **Tier 1, tested on hardware before every release:** Windows, Linux, macOS and Android.
- **Tier 2, passed its hardware checklist but is not tested before every release:** Switch.
- **Tier 3, builds in CI but has not passed its hardware checklist:** Vita.

Emulation can catch a regression between releases, but it does not stand in for hardware.

A platform moves up as it meets what the tier above is held to. Tier 3 moves to tier 2 when
its hardware checklist passes ([Switch](SWITCH.md#hardware-acceptance-checklist),
[Vita](VITA.md#hardware-acceptance-checklist)). Tier 2 moves to tier 1 when someone with the
device tests it before every release, and on it the test suite runs, a recording replays to
the same world hash and a save from another platform loads.

## How to use these docs

Start here, then the three axes (structure → layer → time), then the per-domain subsystem
doc when you need depth. The maps are a reasoning overlay; when they disagree with the
code, the code wins.
