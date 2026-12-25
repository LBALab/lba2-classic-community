# Agent guidance — LBA2 Classic Community

This document helps AI coding assistants (Cursor, Copilot, Claude, etc.) work effectively on this codebase. Read it before making changes or answering questions about the code.

## Principles

The project's principles, each with why it holds and what follows, are in
[docs/PRINCIPLES.md](docs/PRINCIPLES.md). The five below are how they apply to day-to-day work.

1. **Truth hierarchy and doc accuracy:** Code > project docs > external sources. Prefer `docs/GLOSSARY.md`, `docs/LIFECYCLES.md`, etc. over inference. When code and docs conflict, code wins — fix the docs in the same commit or PR (environment trumps willpower; maintainers may forget). Keep `docs/ASM_VALIDATION_PROGRESS.md` and `docs/ASM_TO_CPP_REFERENCE.md` current.

2. **Preserve the nature of the game:** Do not change gameplay, feel, or behavior by default. Fix bugs that alter behavior; do not "improve" behavior without explicit agreement.

3. **Optional features behind flags:** New behaviour that changes the experience is opt-in (build options, config flags, runtime toggles), off by default when it lands. A fix to a bug the original has is on by default and can be switched off; a change that brings back the original's behaviour is a fix and needs no switch; the original stays reachable. The original is the 1990s CD release, not the 2022 Classic release, and where the source and the release disagree the release wins. See [the retail-fix Decision](docs/knowledge/decisions/a-retail-fix-is-a-switch-under-one-row.md).

4. **Quality over speed:** Equivalence tests must pass. Do not relax tests to unblock. Prefer smaller, well-tested changes. Fix bugs before merging.

5. **Cross-platform priority:** Support Linux, macOS, and Windows (desktop) and Android (arm64-v8a / armeabi-v7a, mobile). Contributors and agents may be on any desktop host—do not assume Linux. Avoid platform-specific assumptions (paths, case sensitivity, toolchains). Prefer portable C/C++. No inline x86 in library code. The engine builds on SDL3, which supports [many more platforms](https://github.com/libsdl-org/SDL/blob/main/docs/README-platforms.md)—writing portable code today keeps that door open.

## Never

- Never relax equivalence tests or add approximate comparisons
- Never point a user-facing string at the repo: no `docs/*.md`, no source paths, no issue numbers. Point at `README.txt` (it ships) or, better, say the thing itself. See [CODESTYLE.md "Strings a player reads"](CODESTYLE.md#strings-a-player-reads).
- Never leak the session into a comment. Comments state the constraint or intent that outlives the merge, in the present tense, as if the code had always looked this way. No "used to", no "the old code assumed", no narrating the change you just made or the evidence that motivated it: that belongs in the commit message and the PR body, which is where a reader goes looking for it. Stripping the story must not strip the *why*, so keep the invariant, the hazard, or the non-obvious coupling the code can't show on its own. Bad: `/* a spelling that used to work would now be rejected */`. Good: `/* RES_DISCOVERY parses these with strcasecmp, so the validator must too, or it would reject a spelling that parser accepts. */`
- Never remove French comments or ASCII art
- Never add `__asm__` / inline x86 in LIB386 C++ files. Compiler intrinsics are allowed in one place, `LIB386/H/POLYGON/POLYREAL.H`, which has a portable branch beside them
- Never change gameplay, timing, or feel without explicit approval
- Never assume platform; never add unapproved dependencies
- Never "modernize" C++98 to C++11+ in game code (tests may use newer)
- Never add game assets (art, audio, models, textures) to the repo—they are not redistributable
- Never hardcode API keys, credentials, or secrets
- Never add GPL-incompatible code or dependencies; respect the project license (GPL v2). When copying code from elsewhere, ensure compatibility and proper attribution.
- Never run clang-format on ASM, `LIB386/libsmacker/`, or other excluded files
- Do only what was asked; avoid scope creep (refactoring, "improving" unrelated code)
- When the user's intent is ambiguous, ask before proceeding—do not guess.

## Golden rules

Operational complements to the principles above.

- **ASM is the source of truth.** All equivalence tests compare ASM vs C++ byte-for-byte. Use `ASSERT_ASM_CPP_EQ_INT` for scalars, `ASSERT_ASM_CPP_MEM_EQ` for buffers. See `docs/ASM_TEST_COVERAGE_AUDIT.md` for what "covered" means in practice (branches, side effects, edge inputs, ASM-invalid domains). This applies to ported engine code (LIB386, SOURCES/3DEXT). New SOURCES infrastructure with no ASM original (e.g. console, logging, control harness) is verified by host tests, not ASM equivalence.
- **Think like an archaeologist:** This codebase is a window into 1990s game dev at Adeline Software. Surface historical context when relevant. See `docs/FRENCH_COMMENTS.md` and `docs/ASCII_ART.md`.
- **Search before adding:** Check for existing implementations before adding new code; avoid duplication.
- **Pin fixes with a test or a repro hook.** When fixing a bug, first ask whether the affected logic is pure-data (parsing, serialization, math, projection, sort) — if yes, extracting it into a pure function and adding a host test is usually a small additional refactor and should be done as part of the fix. When automation is impractical (state, timing, UI), ship a manual repro hook instead (a console command, debug menu entry, or build flag). See [CONTRIBUTING.md "Doing good work here"](CONTRIBUTING.md#doing-good-work-here) for the rationale.

## Execution style (Karpathy-inspired)

Apply these behavior rules on every non-trivial task:

1. **Think before coding:** State assumptions explicitly. If intent is ambiguous, ask before implementing. Surface tradeoffs instead of silently picking one path.
2. **Simplicity first:** Prefer the minimum code and the minimum API needed to satisfy the request. Avoid speculative abstractions and "future-proofing" unless requested.
3. **Surgical changes:** Touch only files and lines needed for the requested outcome. Avoid drive-by refactors, formatting churn, or unrelated cleanup.
4. **Goal-driven execution:** Define concrete success criteria (preferably tests or reproducible checks), implement, then verify results before declaring done. Measure against a control (main, or the setting off), and before trusting a new test or probe, show that it fails on the code it should catch.

## Project overview

- **What:** Community fork of the LBA2 (Twinsen's Odyssey) engine for preservation and modernization.
- **Main work:** Porting x86 assembly to C++ while preserving exact behavior. ASM remains the source of truth.
- **Stack:** C++98 game logic, LIB386 engine libraries (C linkage), x86 ASM (UASM), SDL3, libsmacker.
- **Structure:** `SOURCES/` = game logic; `LIB386/` = engine (3D, audio, rendering); `docs/` = reference documentation.
- **Shape:** a core (the game's rules, save and data formats; the platform contracts) under two rings of settings, Shell inside Experimental. The original is the reference: with every setting the port added switched off, the game plays as it did. Platforms are tiered by how often they are tested on hardware. See [docs/ARCHITECTURE.md "The rings and the core"](docs/ARCHITECTURE.md#the-rings-and-the-core).

## Build & test

- **Build:** `cmake -B build && cmake --build build`. Or use presets for your platform: `cmake --preset <preset> && cmake --build --preset <preset>` — `linux`, `macos_arm64`, `macos_x86_64`, `windows_ucrt64` (see `CMakePresets.json`).
- **Game data:** Retail files are not in the repo. See `docs/GAME_DATA.md`. Set `LBA2_GAME_DIR`, use `--game-dir`, or place data in `./data` / `../LBA2` relative to the repo. From anywhere in the clone: `./scripts/dev/build-and-run.sh` or `make run` (repo root).
- **Tests:** Run via Docker: `./run_tests_docker.sh`. Works on Linux, macOS (Docker + QEMU), and Windows (Docker Desktop). Tests require 32-bit x86 + UASM inside the container.
- **Host tests:** `make test` (or `ctest -L host_quick` after configure with `-DLBA2_BUILD_TESTS=ON -DLBA2_BUILD_ASM_EQUIV_TESTS=OFF`). No Docker, no retail files. CI runs these on Linux, macOS, and Windows (see `.github/workflows/*.yml`).
- **Filter:** `./run_tests_docker.sh test_getang2d test_lirot3df`
- **Bisect:** `./run_tests_docker.sh --bisect` to find first divergent draw call
- **Before considering done:** Run `./run_tests_docker.sh` (or N/A if docs-only). If modifying formatted files: run `bash ./scripts/ci/apply-format.sh` (or enable the pre-commit hook — see "Code conventions"); CI also runs the format check.
- **Also before considering done, if the change adds a global, a header include, or a platform conditional:** run `make arch-check`. It holds the code to boundaries this file and CODESTYLE.md already state, and prints the sentence behind whichever one fails. CI runs it on every PR.
- **When tests fail:** Do not relax tests. For ASM↔CPP: use `--bisect` to find first divergence, add debug traces to both ASM and CPP, extract failing inputs into a focused unit test, fix CPP to match ASM. For other bugs: read the relevant subsystem doc (AUDIO, MENU, DEBUG, etc.), map the code path, fix the bug, verify with build/tests.
- **Minimal build** (no audio/video): `-DSOUND_BACKEND=null -DMVIDEO_BACKEND=null` for quick iteration.
- **Switch render resolution at launch:** `--resolution WxH` (e.g. `--resolution 768x480`, `--resolution 1280x720`). Range `320x200` – `1920x1080`, width must be a multiple of 8. Default (no flag) is the compile-time `RESOLUTION_X/Y` (640x480). Useful for sweeping width-dependent bugs from one binary instead of rebuilding per width (see `docs/WIDESCREEN_HARDCODED_DIMS_AUDIT.md`). *Dev-mode for now*: the engine renders correctly, but the 2D UI is still anchored at 640x480 (Tier 2 work).
- **Drive it programmatically:** the CLI control harness boots, restores a save, runs console commands, advances N ticks, writes a JSON state snapshot / PNG, and exits, all in one invocation: `lba2cc --headless --no-autosave --load <save> --tick 30 --dump-state s.json --screenshot s.png --exit`. Use it to verify a runtime change without clicking through the game: compare `--dump-state` before/after, or diff a screenshot. Add `--fixed-dt 16` for byte-reproducible dumps so you can assert exact rather than eyeball. Needs retail data; `tests/automation/run.sh` runs the suite. Modal commands (`give <item>`, `playvideo`) hang a `--exit` run, see caveats. Run `lba2cc --help-all` for the full flag list (plain `--help` is the player-facing subset). See [docs/CONTROL.md](docs/CONTROL.md).
- **Always pass `--headless` (and usually `--no-autosave`).** Without it the engine opens a window, and **the game pauses when that window loses focus**, so a run that loses focus gets a stopped clock and runs in parallel fight over it: six identical `--fixed-dt` runs windowed produced five different sim states, headless they were byte-identical. `--fixed-dt` only buys you determinism inside `--headless`. `--no-autosave` stops the run rewriting `autosave.lba` on your own install (explicit saves, including `savebug`, still work). Two more traps worth knowing: `--exec` fires on the first tick and *races* a `cube` change (which lands the next frame), so use `--exec-at <tick> "<cmds>"` when a command depends on the new scene; and the first frame after `--load` is a full redraw, which hides exactly the partial-frame rendering bugs (stale background, dirty-box) the harness is good at catching.
- **Drive game state, not just saves:** for state- or quest-gated interactions the harness can't reach by input (no movement/menu), use `teleport` / `teleport actor <n>` (position the hero), `varcube` / `vargame <n> [value]` (read or set the scene/game Life variables that gate quest progression), and `lifetrace <objN>` (log an NPC's Life script: comportement/track/zone + every `LF_` condition it evaluates). One `--exec` line can then reproduce an interaction (position + quest flags + script observability) instead of hunting for the exact playthrough save. See [docs/CONSOLE.md](docs/CONSOLE.md).

## When modifying X, do Y

| Modifying | Do | See |
|-----------|-----|-----|
| LIB386 C++ port | Check ASM_VALIDATION_PROGRESS Notes; add/update equivalence test | docs/ASM_VALIDATION_PROGRESS.md |
| SOURCES (game logic) | No ASM tests; use docs/GLOSSARY, LIFECYCLES for domain terms | docs/GLOSSARY.md, docs/LIFECYCLES.md |
| SOURCES/3DEXT/ | Same as LIB386; check ASM_TO_CPP_REFERENCE | docs/ASM_TO_CPP_REFERENCE.md |
| Adding ASM↔CPP test | Use `add_asm_cpp_test()`, include stress test, update `docs/ASM_VALIDATION_PROGRESS.md`; check `docs/ASM_TEST_COVERAGE_AUDIT.md` for the coverage rubric | docs/TESTING.md, docs/ASM_TEST_COVERAGE_AUDIT.md, .github/copilot-instructions.md |
| Audio/video | AIL in LIB386/AIL/; backends SDL, Miles, null | docs/AUDIO.md |
| Android-specific behaviour (JNI, TV detection, storage permission) | Put it behind `LIB386/PLATFORM/SDL3/ANDROID.CPP` (legacy API: `LIB386/H/SYSTEM/ANDROID.H`), stubbed off Android; `<jni.h>` in that TU only. Native objects stay private to the backend. Callers stay `#ifdef`-free | CODESTYLE.md, docs/ANDROID.md, docs/PLATFORM.md §8 |
| Platform input, events, presentation, clocks or host services | Use the SDK-free `PLATFORM/PLATFORM.H` contract. SDK types/calls belong only in the selected platform backend or AIL audio implementation. Physical key IDs belong to `PLATFORM/INPUT.H`; preserve cfg/recording values | docs/PLATFORM_ABSTRACTION.md |
| Adding a platform conditional, a global, an STL include, or a `DEFINES.H` include | `make arch-check` refuses all four outside the layer that owns them. A file that genuinely belongs in the platform layer joins a named list in the checker, and owes a label in the per-module table | scripts/ci/check-arch.py, docs/plan/ARCH_RULES_PLAN.md, docs/ENGINE_GAME_SEAM.md |
| Adding a setting | It lands Experimental, and off unless its feature needs it on; moving into Shell and going on by default are two later steps; a retail fix is the exception, on by default under Fix retail bugs, or under Fix retail exploits when speedruns use the bug (see "Fixing a bug"). Its row says `SETTING_BEFORE(v)` when it switches a behaviour on (`v` switches it off), or `SETTING_BEFORE_NONE` when it only tunes another or is the core's own; `make settings-before-check` refuses a row that says neither, and the camera fixtures start from these values. Its `lba2.cfg` key gets an entry in the menu's `kFields` (ring, role, feature, whether it changes play, page, release); `make settings-fields-check` refuses a key without one. It is `SETTING_RECORDED` unless it only changes how the run is shown or heard. The core reaches it through a hook that does nothing when it is off (`test_ring_off_is_gone.sh`). A tuning value gets no menu row: Shell offers a few tested choices | docs/ARCHITECTURE.md "Moving inward", SOURCES/SETTINGS.H, docs/CAMERA_INTERNALS.md |
| Debug tools | DEBUG_TOOLS (console is always available) | docs/DEBUG.md, docs/CONSOLE.md |
| Verifying a runtime change (scene, hero, inventory, render) | Drive the engine non-interactively and assert on dumped state / a screenshot instead of manual play | docs/CONTROL.md |
| Config / lba2.cfg | Keys, persistence, installer vs game, embedded default. The config beside the game data is read as a layer under the run's own, not copied into it; writes reach the owned file alone | docs/CONFIG.md, docs/GAME_DATA.md |
| Persisting one setting from code | `WriteConfigValue` (PERSO.H), not `DefFileBufferWriteValue`. A bare write is refused while the game data's config is layered under the player's, which is every install that ships one, and a caller that does not check the return reports the setting applied while storing nothing | docs/CONFIG.md |
| Running the engine at all | Pass `--user-dir <tmp>` so the run writes to a folder you own. Without it the run reads and writes the developer's real saves and settings, and a `--language` or a settings change persists there. `--profile <name>` nests inside it; `LBA2_USER_DIR` is the same for a wrapper. Comparing against a build that predates the flag needs `XDG_DATA_HOME`, which is the only lever both honour | docs/GAME_DATA.md, docs/plan/PORTABILITY_PLAN.md |
| Paths, discovery, the writable side | Run `scripts/dev/dist_check.sh` before and after: six assertions across every install you own, non-zero exit. It caught a live defect the day it was written | docs/TESTING.md §6b |
| Anything named `*Version*` | Five unrelated fields share the name; check which one before touching. `DistribVersion` (cfg `Version`) is release identity, `NumVersion` is save layout, `Version_US` is dead | docs/VERSIONS.md, docs/SAVEGAME.md |
| Adding a log or diagnostic line | Prefer `Log_*` (`<SYSTEM/LOG.H>`) at the true severity for committed code; `Log_Debug` is off by default (all sinks), surfacing only at `--log-level`/`loglevel debug`. Throwaway `printf` is fine; don't commit it | "Logging" below, LIB386/H/SYSTEM/LOG.H |
| Code that reads retail HQR data or legacy save formats | Check the rule: never `sizeof(T)`-as-stride for fat structs; use a paired `T_DISK` or field-by-field serialization | docs/ABI.md |
| File with French comments or ASCII art | Preserve; add new comments alongside | docs/FRENCH_COMMENTS.md, docs/ASCII_ART.md |
| New subsystem or reference doc | Create docs/<name>.md; add to docs/README.md; update in same commit | docs/README.md |
| Writing a plan, design trail, or research writeup before the work | Put it in `docs/plan/`, not `docs/`. Add it to the "Plans & research" table in docs/README.md with a status. `docs/` is what the engine does today; `docs/plan/` is what was proposed and why. When a plan lands, mark it Implemented and fold the durable parts into the reference doc; a plan must never be the only description of shipped behaviour | docs/README.md "Plans & research" |
| Adding, moving, or removing a script under scripts/ | Add or update its row in scripts/README.md in the same commit | scripts/README.md |
| Making a script or workflow depend on a new external tool | Add its row to docs/TOOLING.md **and** a probe to `scripts/dev/check-tooling.sh` in the same commit. Never restate a version in the doc — cite the file that pins it | docs/TOOLING.md |
| A change to the core: the game's rules, its save or data formats, or a platform contract (PAL, console output, recording, settings tables, harness) | Find the Decision that covers it, or write one first; a contract grows by adding and does not break | docs/ARCHITECTURE.md "The rings and the core" |
| Any code that affects documented behavior | Update the doc in the same commit | Principle 1 |
| A subsystem the knowledge bundle has a concept for: timing, recording, control, console, transitions, save, input, movement | Read the owning Subsystem under `docs/knowledge/` and its Quirks before changing behaviour that looks wrong; a Quirk is original behaviour that is load bearing and looks like a defect. A change to a contract a concept carries updates the concept in the same PR, and a new load-bearing fact is a new concept rather than a comment. `make knowledge-check` is the gate | docs/knowledge/index.md, docs/knowledge/SCHEMA.md |
| Fixing a bug | First check whether the 1990s release has it (the 1997 source at commit 333929a, or a 90s build where they disagree). If it does, the fix gets its own `fix_` switch, on by default. Then: if the affected logic is pure-data, extract it to a pure function and add a host test; otherwise add a manual repro hook (console command, debug flag) | CONTRIBUTING.md "Doing good work here", [the retail-fix Decision](docs/knowledge/decisions/a-retail-fix-is-a-switch-under-one-row.md) |
| Saying what a platform supports (README, release notes, docs) | Claim nothing beyond its tier; a tagged release ships tier 1 builds only | docs/ARCHITECTURE.md "Where it runs" |
| Editing docs (any `.md`) | Sentence-case headings; bold for structure only (list-item / paragraph leads, table row labels), not mid-sentence emphasis; verify file/line refs; from `docs/`, link to source with `../SOURCES/...` / `../LIB386/...` | "Editing docs" below; CONTRIBUTING.md "Doing good work here" |

## Code conventions

Style rules and rationale (language dialect, indentation, types, C++98, preservation) live in [CODESTYLE.md](CODESTYLE.md) — read it before writing engine code. The agent-critical invariant: **ported original code stays C-style to mirror the ASM; new infrastructure with no ASM original may use conservative C++98 features.** Never modernize game code (see the Never list). When unsure, match the file you are editing.

**Adding a new subsystem: give it its own `.CPP`, and let it own its globals.** Do not grow an original file with code that never existed in 1997, and do not declare a new module's state in `C_EXTERN.H` / `GLOBAL.CPP`. The header declares exactly what the `.CPP` defines, so callers state their dependency in their include list. In a *surface* (cfg, console, CLI, saves, state dumps: generic files that serve every feature) that rule inverts. A surface must not name a feature's variables; it offers a hook and the feature fills it in, as `Foo_ReadConfig` / `Foo_WriteConfig` / `Foo_RegisterCvars`. [SOURCES/CONTROL.CPP](SOURCES/CONTROL.CPP) is the same rule from the other side: it owns the per-run overrides and exposes `Control_HasX` / `Control_GetX` for consumers to ask. Full rule and rationale in [CODESTYLE.md "Where new code goes"](CODESTYLE.md#where-new-code-goes); [SOURCES/FOLLOWCAM.CPP](SOURCES/FOLLOWCAM.CPP) is the worked example. This matters because the dialect rule above is undecidable inside a file that is half original and half new.

**Proving a refactor that should not change behaviour.** Relocation work is worth verifying by comparison, not by argument, and the engine's traces make that cheap: build the base commit and the change, run both under a pinned clock and identical input, and diff the trace. For camera work that is `--fixed-dt 16 --exec "camtrace 1" --exec-at <n> "camnudge ..." --tick <n> --exit`, diffed on the `[cam]` lines; other subsystems have their own (`objtrace`, `lifetrace`, `--dump-state`, `--projrec`). A byte-identical trace is a stronger result than any test asserting the same thing, and it costs one rebuild.

**Resolving an asset path: never hand-roll filename spellings.** Retail files are uppercase while the engine asks in lower case, and the only thing bridging that is `Discover` in [SOURCES/DIRECTORIES.CPP](SOURCES/DIRECTORIES.CPP), which probes as-is, upper, lower and title case, then reads the directory and takes whatever entry matches ignoring case. Build every asset path through `GetResPath` / `GetJinglePath` / `GetMoviePath` / `GetVoicePath` so it inherits that lookup. Writing your own `snprintf` of a candidate name works on the install you tested and silently misses on another: `STREAM.CPP`'s `track<N>.ogg` fallback hand-rolls two spellings and loses every theme track on an all-uppercase install while the jingles keep playing, which reads as "some music is missing" rather than a filename problem.

Formatting mechanics (agent-operational):

- Formatting: clang-format with checked-in `.clang-format`; exclusions live in `.clang-format-ignore` (ASM, `LIB386/libsmacker/`, vendored `stb_*`, and a handful of legacy lookup-table files). When adding vendored third-party code or generated/hand-tuned lookup tables, add the path to `.clang-format-ignore` in the same commit — single source of truth for local scripts, CI, and the pre-commit hook.
- clang-format version: pinned once in `scripts/ci/clang-format-select.sh` (`CLANG_FORMAT_MAJOR`, currently 18). Install that exact version (`clang-format-18`) so local formatting matches CI; the scripts refuse to run a different major rather than silently disagreeing with CI.
- Pre-commit hook (optional, recommended): `git config core.hooksPath scripts/git-hooks` once per clone. It runs clang-format `--dry-run` on staged C/C++ files (respecting `.clang-format-ignore`) and blocks commits with violations. Fix with `bash ./scripts/ci/apply-format.sh && git add -u`. Bypass with `git commit --no-verify` or `SKIP_FORMAT=1` when warranted.

## Logging

One pipe: every log call fans out to `adeline.log` (always), stderr, and the in-engine console. API in [LIB386/H/SYSTEM/LOG.H](LIB386/H/SYSTEM/LOG.H); design and history in [docs/LOGGING_UNIFICATION.md](docs/LOGGING_UNIFICATION.md). This is about ergonomics, not ceremony; it isn't meant to police throwaway debugging.

- **Pick the true severity.** `Log_Info` / `Log_Warn` / `Log_Error`, plus `Log_Raw` for verbatim lines (no severity tag).
- **One master level gates every sink.** A single global level (default `INFO`) is checked before any sink, so it controls `adeline.log`, the terminal, and the console together. Set it with `--log-level <debug|info|warn|error>`, the `LBA2_LOG_LEVEL` env var, or the `loglevel` console command (`Log_SetLevel` in code). Structural framing (the identity banner and section markers, `Log_Banner` / `Log_BeginSection`) bypasses the level so a pasted log stays self-describing even when raised; `Log_Raw` verbatim lines obey the level like normal records.
- **`Log_Debug` is for low-volume, meaningful detail** (a save written, a scene/cube change, an init result), not per-frame or per-object output. Off by default; it surfaces everywhere at once (`adeline.log`, terminal, console) when the level is lowered to `debug` (`--log-level debug` / `loglevel debug`). The test: someone who turns debug on should get signal, not a wall of text. If a line can fire many times a second it does not belong here (see the trace bullet). Varargs like `printf`, so there's no friction reason to prefer `printf` in committed code.
- **Throwaway debugging is your business** — a quick `printf` while iterating is fine; just don't commit it.
- **Spammy per-frame / per-subsystem tracing is a runtime toggle, not a severity.** This is the "trace" tier: high-volume diagnostics you switch on from the console only while chasing a specific problem (the `audio` and `video log` switches are the pattern; `sfxLogEnabled` / `musicLogEnabled` guard the call sites, silent by default). There is deliberately no `TRACE` log level: such traces are usually temporary and pulled once the bug is found, so a persistent severity would be YAGNI. Don't route this kind of chatter through `Log_Debug`.
- **No log categories/channels** (deliberately — YAGNI). To filter by area, prefix the message text (`[SFX]`, `[CD]`) and grep the file.
- `LogPrintf` / `LogPuts` are legacy shims onto the same fan-out — fine where they are; no need to add new calls.
- **The stderr sink always emits, so headless runs are visible.** On a real TTY it's ANSI-coloured; when redirected (harness, CI, `2>file`) it falls back to plain, severity-tagged lines with the same info and no escape codes. So a piped `--load ... --tick ... --exit` run shows the boot log and any `Log_*` output inline on stderr; you don't have to open `adeline.log`. For a debug trace in the harness, add `--log-level debug`. `stdout` stays a pure data channel (`--dump-state`, `--exec` mirror), never logs.
- **Before the sinks exist** (early boot), `Log_*` falls back to stderr so errors still surface.

## Editing docs

For tone and engineering principles, see [CONTRIBUTING.md "Doing good work here"](CONTRIBUTING.md#doing-good-work-here). The rules below are the doc-formatting standard on top of that.

**User-facing vs agent-facing.** README, CONTRIBUTING, CHANGELOG, and most of `docs/` are user-facing — tone matters and the rules below apply. AGENTS.md and `.github/copilot-instructions.md` are agent-facing — accuracy and structure for agents to parse matter most; tone and bold density matter less.

**Formatting:**

- Headings: sentence case. Proper nouns, place names, and acronyms keep their capitals (e.g. "MSYS2", "ASM", "Citadel Island", "GitHub release").
- Bold for structure, not emphasis. Keep list-item leads (`- **Foo:** description`), paragraph leads (`**Note:**`, `**Why:**`), and table row labels. Strip mid-sentence emphasis on inline code, product names, and short noun phrases.
- Italics for semantic markers (`*why*`, `*what*`) are fine. Don't italicise for decoration.
- Leave smart quotes (`"…"`) and `--` (double-hyphen) dashes alone — don't normalise.
- Reflow paragraph hard-wraps for consistency: prefer one paragraph per line and one item per list-row. If a doc mixes wrapped and unwrapped paragraphs, reflow.

**Accuracy (always pair with formatting):**

- **Run `make docs-symbols` after editing a doc that names code, and `make docs-links` for references.** The first checks that a symbol a doc says is in a file is actually defined there, which a link checker cannot: when code moves the path still resolves and the prose still names the old file. Both run in CI (`docs-links.yml`). `make docs-links` needs `lychee` on PATH and skips its link half silently without it, still exiting 0, so confirm its summary line printed rather than trusting the exit code.
- **Run `make knowledge-check` after editing anything under `docs/knowledge/`.** It is the bundle's lint, it runs in CI on every change, and it blocks. Every concept needs `type`, `title`, `description` and `generated`, a Quirk, Decision or Format needs one `owner`, and each type has required body sections; relation and body links resolve inside the bundle. An agent never writes a `human:` actor, and `docs/knowledge/porting/*.md` is regenerated with `scripts/dev/knowledge_porting.py` and never edited. `make knowledge-drift` lists concepts whose cited files changed since their `as_of`.
- **In the bundle, a footnote cites the file as a relative link and the routine in backticks after it.** `make docs-symbols` checks each routine against the file linked nearest before it, and `make knowledge-graph` turns the same links into edges in `graphify-out/graph.json` after a `graphify update .`, so `graphify explain "Routine()"` lists the concepts that guard a routine; a bare path is a citation neither can read.
- **Prefer naming the enclosing function to citing a line number.** Line numbers rot on the next edit to the file, and nothing checks them; a function name is stable and greppable, and `make docs-symbols` verifies it.
- Retail asset files are **UPPERCASE**: `LBA2.HQR`, `RESS.HQR`, `TEXT.HQR`, and so on, in every distribution (Steam, both GOG builds, the retail disc). Name them that way in docs, in user-facing strings, and in shell commands a reader will paste. Lower case is easy to type and names a file nobody has, which sends a stuck player renaming files instead of fixing the real problem. Two deliberate exceptions, both kept lower case on purpose: the token list in [docs/RELEASING.md](docs/RELEASING.md) that exists to show grep false positives, and LBA1 markers in [docs/plan/LBA1_PORT_PLAN.md](docs/plan/LBA1_PORT_PLAN.md).
- Quoting a C identifier or string literal is different from naming a file. `HQR_NAMES.H` spells its constants lower case (`RESS_HQR_NAME "ress.hqr"`), and a doc quoting that source should match the source. Upper case is for "this file is on your disk"; the literal's own case is for "this is what the code says".
- Directory names have no single truth, so leave them alone: Steam ships `Music/` but `VIDEO/` and `VOX/`, and other installs differ. Case discovery handles it.
- Verify file paths, line numbers, function names, and command flags against the working tree before believing them.
- From `docs/`, links to `SOURCES/` or `LIB386/` need the `../` prefix (`[…](../SOURCES/X.CPP)`). Common breakage spot. One level deeper (`docs/plan/`, `docs/widescreen/`) it is `../../SOURCES/...`, and a sibling doc back up in `docs/` is `../CONTROL.md`. `make docs-links` checks these, plus `#anchors` and the `docs/<name>.md` paths named in source comments; CI runs it on every change.
- Cross-check claims about CMake options, presets, and CI workflows against `CMakeLists.txt`, `CMakePresets.json`, and `.github/workflows/`.

**Special cases:**

- Verbatim attributed external content (e.g. [docs/COMPILER_NOTES.md](docs/COMPILER_NOTES.md)): leave entirely as-is.
- Curated content (`docs/FRENCH_COMMENTS.md`, `docs/ASCII_ART.md`, `docs/ASM_VALIDATION_PROGRESS.md`): light touch only — H1 + the project's own framing prose.

## Commit & PR conventions

The **PR title** drives the changelog. `git-cliff` parses it from the
commit log on `main` regardless of which merge mode you pick (merge,
squash, or rebase), so the title has to follow
[Conventional Commits](https://www.conventionalcommits.org/):

```
<type>(<optional scope>): <summary>
```

**`main` takes merge commits by default.** A branch's own commits land on
`main` and stay there, so write each one for a reader who arrives at it from
`git blame` with no memory of the PR. Squash is the exception rather than the
rule: reach for it when a branch's individual commits are not worth keeping
(fixup churn, "address review" churn), and it collapses them into the PR title.

**No AI co-author trailers on commits.** Leave `Co-authored-by:` lines for
Claude, Copilot or any other assistant, and "Generated with" footers, off
commit messages; turn the tool's default off if it adds them. Merge commits
keep every branch commit on `main`, so a trailer on each one repeats down the
whole history without telling a reader anything about that commit, and the
person committing is the author either way. If you want to say a change was
made with an assistant, say it once in the PR body.

Allowed types:

| Type       | Use for                                                     |
|------------|-------------------------------------------------------------|
| `feat`     | New feature visible to players or contributors              |
| `fix`      | Bug fix                                                     |
| `port`     | ASM → C++ port work (fork-specific, distinct from refactor) |
| `perf`     | Performance improvement, no behavior change                 |
| `refactor` | Code restructuring, no behavior change                      |
| `docs`     | Documentation only                                          |
| `test`     | Adding or tightening tests                                  |
| `build`    | Build system, CMake, presets                                |
| `ci`       | CI workflow plumbing (matrix, runners, labels). For user-facing CI work like a release pipeline that ships binaries, prefer `feat:` so it lands in **Added** where end-users look. |
| `chore`    | Housekeeping — **skipped from the public changelog**        |

Scope is optional but useful (`fix(credits): ...`, `port(SORT): ...`).

A lightweight CI check (`.github/workflows/pr-title.yml`) verifies the PR
title format. **Individual commits inside the PR are not format-checked:**
only the PR title is enforced. That is about enforcement, not about care:
under the default merge mode those commits are what `main` keeps.
Contributors do not need to edit `CHANGELOG.md`;
it is regenerated at release time. Use `chore:` for any PR you want kept
out of the public changelog (formatting, tooling, internal cleanups).
See [docs/RELEASING.md](docs/RELEASING.md).

**The PR body follows [.github/PULL_REQUEST_TEMPLATE.md](.github/PULL_REQUEST_TEMPLATE.md):** what and why, how it was checked and against what control, and what was not checked. `gh pr create --body` does not load the template, so copy its sections.

**Do not include `(#issue_num)` in the PR title.** When a PR is
squash-merged, GitHub appends `(#PR_num)` to the resulting commit subject
— if the title already contained `(#issue_num)`, the commit ends up with
both: e.g. `fix(credits): ... (#65) (#66)`. Reference issues in the PR
*body* instead, using GitHub's standard keywords (`Closes #65`,
`Fixes #65`, `Refs #65`).

## Further reading

- [LICENSE](LICENSE) — GPL v2; project license
- [CODESTYLE.md](CODESTYLE.md) — Canonical code-style rules: language dialect by zone, indentation, types, C++98, preservation
- [CONTRIBUTING.md](CONTRIBUTING.md) — Contribution workflow, formatter mechanics, PR workflow
- [.github/copilot-instructions.md](.github/copilot-instructions.md) — Detailed ASM↔CPP workflow, polyrec debugging, test patterns, common pitfalls
- [docs/FEATURE_WORKFLOW.md](docs/FEATURE_WORKFLOW.md) — Reasoning and docs for big features (console, headless, menu, camera)
- [docs/BUG_HUNTING.md](docs/BUG_HUNTING.md): finding defects nobody reported, with socket-driven fuzzing under sanitizers and the oracle checks that make a green result mean something
- [docs/README.md](docs/README.md) — Full documentation index
- [docs/knowledge/index.md](docs/knowledge/index.md): the knowledge bundle, what is true about the engine and why, one concept per file; [SCHEMA.md](docs/knowledge/SCHEMA.md) is its house profile and [subsystems/knowledge.md](docs/knowledge/subsystems/knowledge.md) its charter, read before adding or generating a concept
- [scripts/README.md](scripts/README.md) — Catalogue of developer, CI, and packaging scripts (maintained vs. spike)
- [docs/TOOLING.md](docs/TOOLING.md) — External tools the repo expects, tiered by what breaks without them; `scripts/dev/check-tooling.sh` probes them
