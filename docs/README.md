# Documentation

Index of documentation in this repository.

**New to the fork?** Start with the root [README](../README.md) (First clone + prerequisites), then [GAME_DATA.md](GAME_DATA.md) for retail files and discovery (you are not required to use a fixed layout — see overrides there).

## Engine reference

| Doc | Description |
|-----|-------------|
| [GLOSSARY.md](GLOSSARY.md) | Domain terms (Cube, Zone, T_OBJET, scripts, hero, collision, enums) with code locations. |
| [LIFECYCLES.md](LIFECYCLES.md) | Main loop order, scene load, object/hero/animation lifecycles and where they live in code. |
| [SCENES.md](SCENES.md) | All 222 cubes by island with location names; interior/exterior; object and zone counts. |
| [ZONES.md](ZONES.md) | The scene trigger layer: what each of the ten zone types reads from its eight opaque `Info` slots, the `Info7` flag word, camera zones and the authored shot they carry (and which parts of it the Auto camera honours), and inspecting zones with `zonelist`. |
| [SCRIPTS.md](SCRIPTS.md) | Life and Track scripts: where they sit in `SCENE.HQR`, how jumps and conditions are encoded, every opcode's operands, how far that is verified against the shipped data, the disassembler (`scripts/dev/scene_disasm.py`), and editing a script as text and putting it back (`scripts/dev/scene_asm.py`). |
| [IMPACT_SCRIPTS.md](IMPACT_SCRIPTS.md) | Effects subsystem: IMPACT bytecode + FLOW particle emitters + POF wireframe shapes — runtimes (`DoImpact`, `CreateParticleFlow`, `PofDisplay3DExt`), the on-disk formats, the shipped data, and decoder/compiler tools (`scripts/dev/impact_disasm.py`, `flow_dump.py`, `pof_dump.py`). |
| [MENU.md](MENU.md) | Game menu flow, layout, localization, submenus, and entry points. |
| [TEXT.md](TEXT.md) | Text and localization: the `TEXT.HQR` format (language x bank entry pairs, order/text banks, the attribute byte), id resolution, the two fonts and their codepages, the dialogue engine, and why community strings must live in source. |
| [CONFIG.md](CONFIG.md) | lba2.cfg lifecycle, keys, and what each does (original vs community). |
| [VERSIONS.md](VERSIONS.md) | Every "version" field in the engine and what it does: `DistribVersion` (the `Version` config key) and its six branch sites, the dead `Version_US`, installer-only keys, save-layout `NUM_VERSION`, and what the pressed discs actually declare. |
| [SAVEGAME.md](SAVEGAME.md) | .lba save format: lifecycle, binary layout, version compatibility, save editors, LBALab tools. |
| [ACHIEVEMENTS.md](ACHIEVEMENTS.md) | The Steam release's 20 achievements, checked by the engine and kept on the player's machine (off by default): what each one looks for in the game's state and the script that sets it, older saves, cheats, the store file. |
| [CAMERA.md](CAMERA.md) | Player guide to the camera: switching on the Auto camera (`FollowCamera`, community addition), its controls, what it does, and its settings. |
| [CAMERA_INTERNALS.md](CAMERA_INTERNALS.md) | Camera internals: interior (iso) vs exterior (perspective), CameraCenter, camera zones, and how each piece of the Auto camera works. |
| [TIMING.md](TIMING.md) | Engine timing: TimerSystemHR vs TimerRefHR, LockTimer vs SaveTimer semantics, ManageTime call sites, fixed-dt overlay, and the 1997 `ManageTime` bug history. |
| [TRANSITIONS.md](TRANSITIONS.md) | Scene and FMV transitions: the fade-out / load / fade-in reveal, why the palette must be black when a scene is composited, `PlayAcf`'s leave-black contract, the `FlagFade`/`FlagBlackPal` state, and the pop regression classes (#353/#404). |
| [MOVEMENT_FRAMERATE.md](MOVEMENT_FRAMERATE.md) | Why movement speed is frame-rate dependent (#358): animation-baked locomotion, the two couplings in `ObjectSetInterDep`, evidence, and the fixed-simulation-timestep fix. |
| [SPRITES.md](SPRITES.md) | Sprite system: UI / world-extra / 3D-anim lanes, `ScaleSprite` vs `ScaleSpriteTransp`, perspective scale (`CalculeScaleFactorSprite`), sort-tree integration. Magic-ball case study. |
| [LBA_EDITOR.md](LBA_EDITOR.md) | What `LBA_EDITOR`/`PERSO` paths still do: editor capabilities, runtime hooks, and likely missing pieces. |

## Architecture

The engine mapped as a whole: layers, the engine/game membrane, and the on-disk data contract. Start with [ARCHITECTURE.md](ARCHITECTURE.md).

| Doc | Description |
|-----|-------------|
| [PRINCIPLES.md](PRINCIPLES.md) | The principles the rules follow from, each with why it holds and what it means in practice. Reason from these where no rule covers a case. |
| [ARCHITECTURE.md](ARCHITECTURE.md) | Overview + roadmap: the three axes (structure / layer / time), the engine/game membrane, the north-star (one engine, two games), the rings and the core. |
| [ARCHITECTURE_GLOBALS.md](ARCHITECTURE_GLOBALS.md) | Structure axis: which of the ~200 globals each domain owns; the shared-state bus. |
| [ENGINE_GAME_SEAM.md](ENGINE_GAME_SEAM.md) | Layer axis: engine vs game vs platform, with every module pinned (live/dormant) and the dual-path format seams. |
| [ENGINE_GAME_INTERFACE.md](ENGINE_GAME_INTERFACE.md) | The engine↔game membrane: the Life/Track per-object script VM. |
| [PLATFORM_ABSTRACTION.md](PLATFORM_ABSTRACTION.md) | SDK-free platform contract, SDL3 implementation, input/frame/host-service ownership, AIL audio boundary, backend extension and remaining libretro loop work. |
| [ENGINE_FILE_FORMATS.md](ENGINE_FILE_FORMATS.md) | Data contract: the Adeline on-disk formats (HQR, LZ, body, anim, sprite, samples, XMIDI, XCF), each with its cross-title version timeline. |
| [LBA1_PORTING_SURFACE.md](LBA1_PORTING_SURFACE.md) | Per-subsystem cost of hosting LBA1 on this engine; verified against LBA1 retail data. |

## Build & debug

| Doc | Description |
|-----|-------------|
| [TOOLING.md](TOOLING.md) | Every external tool the repo expects, tiered by what breaks without it: build & run, pass review, per lane, nice to have. Version floors are cited, never restated. `scripts/dev/check-tooling.sh` probes the lot. |
| [WINDOWS.md](WINDOWS.md) | Building on Windows with MSYS2; game files, toolchain. |
| [ANDROID.md](ANDROID.md) | Building, packaging, and running on Android (arm64-v8a / armeabi-v7a): NDK + SDL3 cross-build, APK bundler, 16 KB pages, game-data placement, touch overlay. |
| [IOS.md](IOS.md) | Experimental iOS and iPadOS: the unsigned rolling `.ipa` for a sideloading tool, or `scripts/dev/build-ios.sh` to build, sign with a free Apple ID and install from a Mac; game data and saves in the Files app, the 7-day limit. |
| [SWITCH.md](SWITCH.md) | Nintendo Switch homebrew: pinned Docker SDK, SDL2 backend, NRO packaging, SD-card layout and hardware acceptance checklist. |
| [XBOX.md](XBOX.md) | Xbox in Developer Mode: install the rolling `.appx` and copy game files from a web browser, update, back up saves, known limits. |
| [VITA.md](VITA.md) | PlayStation Vita homebrew: pinned Docker/GXM SDK, VPK installation, handheld controls, FTP/companion deployment and hardware acceptance checklist. |
| [GAME_DATA.md](GAME_DATA.md) | Retail game files: `LBA2_GAME_DIR`, `--game-dir`, discovery order, dev layouts. |
| [DISC_IMAGE_SOURCE.md](DISC_IMAGE_SOURCE.md) | Reading retail assets straight from a raw ISO/BIN disc image (GOG `LBA2.GOG`): ISO9660 reader, mount + `OpenRead` fallback, in-image music. Plus the retail CD assessment (US "Twinsen's Odyssey" rip) and the plan for CD-DA music, other containers and multi-track cues. |
| [DEBUG.md](DEBUG.md) | Original Adeline debug tools (DEBUG_TOOLS=ON): overlay, F9 screenshot, bug save/load, cheats, scene selection. |
| [CONSOLE.md](CONSOLE.md) | Quake-style debug console (always available): backtick/F12, commands and cvars. |
| [CRASH_INVESTIGATION.md](CRASH_INVESTIGATION.md) | Runbook for a crash you already have: symbolizing a player's `CRASH` block, ASan builds (preload or static link), inspecting state at the fault, reading ASan output, pointer-arithmetic traps, and pinning the fix with a regression test. |
| [BUG_HUNTING.md](BUG_HUNTING.md) | Runbook for finding defects nobody has reported: driving the control socket through player-shaped sequences under ASan/UBSan, un-merging the memory arena so spills are visible at all, and the oracle discipline that decides whether a green result means anything. |
| [CONTROL.md](CONTROL.md) | CLI control harness: drive the engine non-interactively (`--load`/`--exec`/`--tick`/`--dump-state`/`--screenshot`/`--exit`) for automation and regression. |
| [RECORDING.md](RECORDING.md) | Session recording: capture a played session and replay it into the same simulation, with a per-tick state digest naming the first tick that stops matching. |
| [RELEASING.md](RELEASING.md) | Maintainer recipe for cutting a release: versioning, the `1.0` bar, `git-cliff`, engine version vs `NUM_VERSION`. |
| [CI.md](CI.md) | GitHub Actions workflows: validation vs release tiers, triggers, path filtering, the docs-only gate, branch protection. |

## Testing

| Doc | Description |
|-----|-------------|
| [TESTING.md](TESTING.md) | Test suite architecture, Docker ASM equivalence, host discovery tests, and CI workflow summary. |
| [POLYREC.md](POLYREC.md) | Polygon record/replay harness: `.lba2polyrec` format, capture and replay pipelines, what the byte-for-byte comparison checks, scope, and extension points. |
| [PERFTRACE.md](PERFTRACE.md) | Per-frame timing capture: console-driven ring buffer for diagnosing high-res / platform-specific frame-pacing without rebuilding. |

## Preservation & culture

| Doc | Description |
|-----|-------------|
| [FRENCH_COMMENTS.md](FRENCH_COMMENTS.md) | Curated French comments from the codebase with English translations. |
| [SPEEDRUN_MECHANICS.md](SPEEDRUN_MECHANICS.md) | Why the techniques used in runs work, read from the engine: the behaviour-switch animation rewind, the take-off foot chosen by animation keyframe events, hold versus re-press, simultaneous-opposite resolution, the magic overflow and the switch that keeps it, and what preserving the original behaviour alongside fixes would take. |
| [ASCII_ART.md](ASCII_ART.md) | Catalog of ASCII art banners in the original source files. |

## Porting & technical

| Doc | Description |
|-----|-------------|
| [BIT_EXACTNESS.md](BIT_EXACTNESS.md) | What "bit exact" / "byte identical" actually means here: the three kinds (format contract, ASM-parity oracle, regression tripwire), when byte-identity is the goal vs a proxy, and the rule for when a byte diff is acceptable. |
| [CONTROLLER.md](CONTROLLER.md) | Manual camera (orbit, elevation, zoom) and the input sources that drive it: keyboard, mouse, gamepad. |
| [FEATURE_WORKFLOW.md](FEATURE_WORKFLOW.md) | Reasoning and docs for big features: console commands, headless mode, menu changes, camera. Plus the order to run a refactor in, and what a refactor has to promise. |
| [AUDIO.md](AUDIO.md) | Audio system: AIL contract, SDL backend, sound scripting patterns, known issues. |
| [MUSIC.md](MUSIC.md) | Music state machine: track routing, the `PlayMusic` decision + `NextMusic` deferred-switch queue, the two-layer pause/park model + `STREAM_PARK.H` seam, WAV vs OGG decode/cache, and the host test coverage. |
| [ASM_TO_CPP_REFERENCE.md](ASM_TO_CPP_REFERENCE.md) | Which modules are ported from ASM to C++ in this fork. |
| [ASM_VALIDATION_PROGRESS.md](ASM_VALIDATION_PROGRESS.md) | Per-pair equivalence-test status across LIB386 ASM/CPP pairs. |
| [ASM_TEST_COVERAGE_AUDIT.md](ASM_TEST_COVERAGE_AUDIT.md) | Rubric and progress for strengthening existing equivalence-test coverage (branches, side effects, edge inputs). |
| [COMPILER_NOTES.md](COMPILER_NOTES.md) | Calling conventions and compiler-related notes. |
| [GFX_OPTIONS.md](GFX_OPTIONS.md) | Variables and locations for graphical quality options. |
| [WIDESCREEN.md](WIDESCREEN.md) | Widescreen and HD as built: render and UI coordinate spaces, how each surface grows, what is left as a choice, how it is tested. |
| [WIDESCREEN_PROJECTION_AUDIT.md](WIDESCREEN_PROJECTION_AUDIT.md) | Projection 4:3 audit: where projection hardcodes the screen centre and 640, culling/preclip sites, and what PR #134 did and did not route. |
| [ABI.md](ABI.md) | Rule for reading 32-bit DOS-era data on 64-bit hosts; catalogue of fat types; compile-time guards. |
| [PLATFORM.md](PLATFORM.md) | High-level map of host assumptions (pointer ABI, endianness, FP precision, ASM, OS boundary) with status badges and next-step pointers. |
| [RENDERER.md](RENDERER.md) | Hardware-accelerated render path: the behavior-owning common layer and the GL / SDL3-GPU backends behind a vtable, shared shaders, build flags and status. |

## Plans & research

Design trails, in [plan/](plan/). A plan is written before the work and kept afterwards as
the record of why it was built that way; the reference docs above describe what the engine
does today, and are the ones to read first. **Implemented** means the plan landed and the
doc is now history: where it disagrees with the code, the code wins.

| Doc | Status | Description |
|-----|--------|-------------|
| [AUTOMATION_RESEARCH.md](plan/AUTOMATION_RESEARCH.md) | Implemented | Phase 1 findings behind the CLI harness: what could be driven from outside the game loop, and at what cost. |
| [AUTOMATION_PLAN.md](plan/AUTOMATION_PLAN.md) | Implemented | Design trail for the `CONTROL` module (`--load`, `--exec`, `--tick`, `--dump-state`), with as-built notes on where the implementation diverged. See [CONTROL.md](CONTROL.md) for usage. |
| [FIXED_DT_RESEARCH.md](plan/FIXED_DT_RESEARCH.md) | Implemented | Phase 1 mapping of the engine's loop classes and which of them wall-clock timing makes irreproducible. |
| [FIXED_DT_PLAN.md](plan/FIXED_DT_PLAN.md) | Implemented | Design for `--fixed-dt <ms>`, the harness-only virtual clock that makes `--dump-state` byte-reproducible. See [TIMING.md](TIMING.md) for the clocks as they stand. |
| [INPUT_SIM_PLAN.md](plan/INPUT_SIM_PLAN.md) | Implemented | Design for driving the hero headlessly with sustained, combinable input (`input seq` / `fseq`), and the throttle-drop regression class it exists to catch. |
| [SAVE_WIRE_PLAN.md](plan/SAVE_WIRE_PLAN.md) | Implemented | Derivation of the bit-exact 32-bit save wire format (276-byte stride) and the four layout decisions behind `SAVEGAME_WIRE`. |
| [PORTABILITY_PLAN.md](plan/PORTABILITY_PLAN.md) | Implemented | Keeping several installs out of each other's saves and settings: `--user-dir`, `--profile`, the `portable.txt` marker, and the config read as a chain rather than a copy. |
| [RELEASE_DETECTION_PLAN.md](plan/RELEASE_DETECTION_PLAN.md) | Implemented | Why the release is read off the data as well as the config: what `DistribVersion` decides, and separating the publisher splash from the release identity. See [VERSIONS.md](VERSIONS.md). |
| [BOOT_LOG_PLAN.md](plan/BOOT_LOG_PLAN.md) | Implemented, partly superseded | Boot log and exit screen. Its per-sink severity model was reworked into the single global log level described in [LOGGING_UNIFICATION.md](LOGGING_UNIFICATION.md). |
| [CRASH_REPORT_PLAN.md](plan/CRASH_REPORT_PLAN.md) | Implemented | Recording native crashes in `adeline.log` on all four platforms and keeping the previous run's log: the decisions taken, the research, prototype results from macOS, Linux and Android, the design per platform, and where the implementation diverged from it once measured. See [the logging concept](knowledge/subsystems/logging.md) for what the engine does today. Tracks #680. |
| [INIT_RESEARCH.md](plan/INIT_RESEARCH.md) | Research | Initialisation path from `main` to a running scene: boot phases, new-game vs load-save, timing/speed model, cleanup candidates, verbatim TODO inventory. |
| [INPUT_REPLAY_RESEARCH.md](plan/INPUT_REPLAY_RESEARCH.md) | Research | Capturing input per tick and replaying a session as a gameplay-regression net, the counterpart to the draw-call [polyrec](POLYREC.md). No implementation. |
| [INPUT_RESEARCH.md](plan/INPUT_RESEARCH.md) | Research | The input system as a whole: the two funnels and which devices depend on the unbindable one, what each device can and cannot express, the open issues clustered, and nine gaps no issue records. |
| [INPUT_DOOM3_RESEARCH.md](plan/INPUT_DOOM3_RESEARCH.md) | Research | Doom 3's input path read from the GPL release, and which of its decisions apply here: fixed sample rate, impulses off level bits, per-subsystem inhibit, and command demos with a consistency hash. |
| [RECORDING_RESEARCH.md](plan/RECORDING_RESEARCH.md) | Research | Where a Doom 3 style recording system would attach: the four layers it could sit at, the one function wide enough to carry the whole digital funnel and the three analog values that sit outside it, why the index is input polls rather than ticks, and what a recording carrying its own state hash buys for fixtures, attract demos and bug reports. Tested with an uncommitted prototype: a keyboard-driven session replays bit-for-bit, an existing fixture's trajectory replays four times faster than the fixture runs, and the clock, not the input or the oracle, is what a real session costs. |
| [DIGEST_MEMBERSHIP.md](plan/DIGEST_MEMBERSHIP.md) | Implemented | A membership rule for the state digest, so a field is compared only when a replay can be made to start from it. Four classes, declared where each field is hashed. The five globals no savegame carries are carried in the recording and installed by the replay rather than dropped from the hash, because all five reach the simulation; measured on nine contributed recordings, seven mismatch at tick 0 with nothing having diverged. Prices grouped per-tick hashes and drops them: a plain tick is 19.8 bytes and five group hashes are 40. Companion to [RECORDING.md](RECORDING.md). |
| [ENGINE_RENDER_SPLIT_RESEARCH.md](plan/ENGINE_RENDER_SPLIT_RESEARCH.md) | Research | What it would take to give the simulation a clock of its own the way Doom does. Half of it shipped with #358; the rest is five couplings, measured: 21 modal loops that own the clock, 46 renderer calls from game code, the world writes in `AffScene`, a present that is also the tick and the event pump, and input sampled per frame rather than per tick. Companion to [MOVEMENT_FRAMERATE.md](MOVEMENT_FRAMERATE.md) and [TIMING.md](TIMING.md). |
| [ENGINE_TICK_POLICY_SURVEY.md](plan/ENGINE_TICK_POLICY_SURVEY.md) | Research | Step A of the ladder in [ENGINE_RENDER_SPLIT_RESEARCH.md](plan/ENGINE_RENDER_SPLIT_RESEARCH.md), surveyed and measured: whether the four policies that decide when to mint virtual time can become one, what a present costs at each modal surface, the two loops that deadlock if presents stop minting, and the waits that have no clock source at all under a pinned clock. |
| [RECORDER_OBSERVER_REVIEW.md](plan/RECORDER_OBSERVER_REVIEW.md) | Research | Architecture review of the session recorder against what it is for: the recorder is an observer, a scheduler and a session manager in one, and only the first can be passive. Holds the perturbation ledger in one place, argues the digest needs a three-category membership rule that a contributor had already written out by hand, reads Doom's demo system for what it settles and the one place it argues back, argues for preferring the reading that has no preconditions, argues the recorder's value is entirely in being believed and prices the gate that would make it so (its general lessons live in [BUG_HUNTING.md](BUG_HUNTING.md)), prices the entry-condition gate at a prefix test, argues build identity belongs in its own header lines rather than welded into `build.flags`, and prices step A of the engine-tick ladder, which deadlocks as the ladder states it because the modal loops take their clock from the present, and records four figures withdrawn to a replay arm that had no game to replay into. Companion to [RECORDING_RESEARCH.md](plan/RECORDING_RESEARCH.md). |
| [INPUT_PLAN.md](plan/INPUT_PLAN.md) | Proposed | Awaiting go/no-go: seven increments making input a subsystem, ordered so each de-risks the next. Scope excludes a new control scheme, with the reason measured rather than preferred. Companion to [SPEEDRUN_MECHANICS.md](SPEEDRUN_MECHANICS.md). |
| [LBA1_PORT_PLAN.md](plan/LBA1_PORT_PLAN.md) | Proposed | Awaiting go/no-go: how to bring LBA1 to this groundwork. Costs three paths, recommends hosting LBA1 content on the lba2cc engine behind a game-id, with a feasibility-spike ladder. Companion to [LBA1_PORTING_SURFACE.md](LBA1_PORTING_SURFACE.md). |
| [PLATFORM_PAL_PLAN.md](plan/PLATFORM_PAL_PLAN.md) | Partially implemented | Historical SDL-surface audit and RFC #120 reconciliation. SDK-free routing, SDL3 and null backends are implemented; loop inversion remains deferred. See [PLATFORM_ABSTRACTION.md](PLATFORM_ABSTRACTION.md). |
| [REFACTOR_ROADMAP.md](plan/REFACTOR_ROADMAP.md) | Living | Which areas are worth restructuring and what each one buys, ordered by what tests cover them rather than by how untidy they are. Measures what CI can actually see: 5% of `SOURCES/`, and no 1997 game logic at all. Companion to [FEATURE_WORKFLOW.md](FEATURE_WORKFLOW.md) Example 5. |
| [ARCH_RULES_PLAN.md](plan/ARCH_RULES_PLAN.md) | Implemented | Checking the boundaries the docs already state: seven rules from CODESTYLE and AGENTS.md, each measured against the tree, plus the four candidates deliberately left out. Companion to [REFACTOR_ROADMAP.md](plan/REFACTOR_ROADMAP.md). |
| [MENU_PLAN.md](plan/MENU_PLAN.md) | Proposed | Options sorted by category (Discussion #782) in a new menu beside today's, behind a switch: pages as data written through the settings table, the Original and Improved presets, `lba2.cfg` grouped like the menu and holding only what the player chose, what an update may change, a north star for a Modern UI that scales to the screen, the checks that hold it to the original, and how a playable prototype's code is carried in. Takes the place of [REFACTOR_ROADMAP.md](plan/REFACTOR_ROADMAP.md) §3's split. |
| [RENDER_INTERP_PLAN.md](plan/RENDER_INTERP_PLAN.md) | Proposed | Smooth motion above the sim rate (#412), building on the fixed-timestep sim in [MOVEMENT_FRAMERATE.md](MOVEMENT_FRAMERATE.md). Nothing landed. |
| [GPU_SCENE_PLAN.md](plan/GPU_SCENE_PLAN.md) | Phase 3 In Progress | Moving scene drawing from the software Log path onto the GL / SDL3 GPU backends behind one flag: interior room quads (phase 1), interior bodies (phase 2), then opaque world sprites and the front-wall re-blit + R8 present + exterior inventory plate + behaviour-modal plate + blend sprites + scaled opaque sprites + exterior flow particles + HUD text (phase 3, landed — readback deletion and the staging-upload shrink still open), all batched through the renderer core. Menus and text are evaluated last and expected to stay software. |

## Knowledge bundle

The record of what is true about the engine and why, kept as an [OKF v0.2](https://github.com/GoogleCloudPlatform/knowledge-catalog/tree/main/okf) bundle in [knowledge/](knowledge/): one concept per file, typed frontmatter, and an `equivalence` field that says what evidence backs a claim. Written for agents and for the people who review them. The reference docs above stay the text people read; the bundle owns the invariants they have to satisfy.

| Doc | Description |
|-----|-------------|
| [knowledge/index.md](knowledge/index.md) | Index of the bundle, grouped by concept type. |
| [knowledge/SCHEMA.md](knowledge/SCHEMA.md) | The house profile: six concept types, typed relations, the trust and equivalence fields, and the lint rules that make the bundle checkable rather than conventional. |

## External resources

| Resource | Description |
|----------|-------------|
| [LBA Classic Doc](https://lba-classic-doc.readthedocs.io/) | Read the Docs: engine documentation. |
| [README Links](../README.md#links) | Official site, Discord, GOG/Steam. |
