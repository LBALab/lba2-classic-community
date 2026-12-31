# Retail fixes: plan

How a fix to a bug the original game has (label `retail`) stays reversible. Decided on
[#760](https://github.com/LBALab/lba2-classic-community/issues/760); the first user is #747
(PR #759). This plan is what that PR builds.

**Retail means what shipped in the 1990s**: the 1997 CD releases (DOS and Windows 95). The 2022
Classic release is a later port, not a reference. Where the two differ, the 90s build is the
original, and lba2cc matching the 2022 release instead is a port difference to put back, not a retail
bug. Evidence for "the original does this" comes from a 90s build or the 1997 source (commit
333929a), and the 2022 release is at most a second witness.

## The decision, in short

- One options-menu row, **Fix retail bugs**: Yes / No. Default Yes. No means retail rules,
  including any fix added in a later version.
- Each fix has its own setting, in `lba2.cfg` and the console. Changing one from the console
  switches the row to **Custom**. The row shows Custom only once a fix's setting differs from
  its default, or when the cfg says Custom.
- Yes and No never overwrite the per-fix settings, so going back to Custom brings them back.
- Recordings carry the row and every fix's setting.
- No setting for: #511 (it restored retail behaviour), #745's slide along forbidden ground (goes
  back to the CD release's behaviour), fixes that only change what is seen or heard, and fixes
  where the original had no defined result to go back to (memory corruption). See "What the
  backlog needs" for where that line falls.
- The "Retail rules" watermark and presets are later work (presets with #733).

## Where it fits

The settings table in [SETTINGS.H](../../SOURCES/SETTINGS.H) already gives everything a fix
needs from one row: the cfg key, the console cvar with its range, the recording header line, the
replay borrow, and a value from before (`SETTING_BEFORE`) that `settings_before <prefix>` applies.
[FOLLOWCAM.CPP](../../SOURCES/FOLLOWCAM.CPP) is the worked example of a module that owns a table
and hands it to the surfaces through `_ReadConfig` / `_WriteConfig` / `_RegisterCvars` /
`_Settings`, and [the camera's decision](../knowledge/decisions/one-auto-camera-each-behaviour-a-switch.md)
is the same shape: one feature, each behaviour a switch.

What is new is one row that overrides the others. Nothing in the table does that today.

## Design

### Module

`SOURCES/RETAILFIX.CPP` and `RETAILFIX.H`, a new module that owns its globals (AGENTS.md, "Adding
a new subsystem"). It exposes:

```c
typedef enum {
    RETAIL_FIX_FOUND_OBJ_WALK, /* #747 */
    RETAIL_FIX_TERRAIN_SEAMS,  /* #144, added later */
    RETAIL_FIX_COUNT
} T_RETAIL_FIX;

#define RETAIL_FIXES_NO 0
#define RETAIL_FIXES_YES 1
#define RETAIL_FIXES_CUSTOM 2

S32 RetailFix_On(T_RETAIL_FIX fix);   /* what a fix site asks */
void RetailFix_MenuSelect(void);      /* the menu row: the next value, through Settings_Apply */
void RetailFix_ReadConfig(void);
void RetailFix_WriteConfig(void);
void RetailFix_RegisterCvars(void);
const T_SETTING *RetailFix_Settings(S32 *count);
```

`RetailFix_On` is the only thing a fix site calls:

```c
master == RETAIL_FIXES_CUSTOM ? per_fix[fix] : master
```

The arithmetic (`RetailFix_Effective`, `RetailFix_NextMenuValue`) goes in the header as
`static inline` over plain values, the way `Settings_Coerce` is, so a host test covers it without
booting anything.

### Rows

| cfg key | cvar | type | default | min..max | before | recorded | lifecycle |
|---|---|---|---|---|---|---|---|
| `RetailFixFoundObjWalk` | `fix_found_obj_walk` | TRUTHY | 1 | 0..1 | 0 | yes | retail fix: permanent |
| `RetailFixTerrainSeams` | `fix_terrain_seams` | TRUTHY | 1 | 0..1 | 0 | yes | retail fix: permanent (#144, added later) |
| `RetailFixPenguinPickups` | `fix_penguin_pickups` | TRUTHY | 1 | 0..1 | 0 | yes | retail fix: permanent (#749, added later) |
| `RetailFixWanniesClover` | `fix_wannies_clover` | TRUTHY | 1 | 0..1 | 0 | yes | retail fix: permanent (#750, added later) |
| `RetailFixSharedClover` | `fix_shared_clover` | TRUTHY | 1 | 0..1 | 0 | yes | retail fix: permanent (#751, added later) |
| `RetailFixJetpackTurn` | `fix_jetpack_turn` | TRUTHY | 1 | 0..1 | 0 | yes | retail fix: permanent (#748, added later) |
| `RetailFixBazaarHolomap` | `fix_bazaar_holomap` | TRUTHY | 1 | 0..1 | 0 | yes | retail fix: permanent (the Desert bazaar's holomap, added later) |
| `RetailFixNearScenery` | `fix_near_scenery` | TRUTHY | 1 | 0..1 | 0 | yes | retail fix: permanent (scenery close to the camera, added later) |
| `RetailFixFlightHeight` | `fix_flight_height` | TRUTHY | 1 | 0..1 | 0 | yes | retail fix: permanent (#498, added later) |
| `RetailFixRunningJump` | `fix_running_jump` | TRUTHY | 1 | 0..1 | 0 | yes | retail fix: permanent (#746, added later) |
| `RetailFixStairWall` | `fix_stair_wall` | TRUTHY | 1 | 0..1 | 0 | yes | retail fix: permanent (#818, added later) |
| `RetailFixOutdoorCorner` | `fix_outdoor_corner` | TRUTHY | 1 | 0..1 | 0 | yes | retail fix: permanent (#745, added later) |
| `RetailFixOutdoorCrossing` | `fix_outdoor_crossing` | TRUTHY | 1 | 0..1 | 0 | yes | retail fix: permanent (#707, added later) |
| `RetailFixes` | `fix_retail` | OR_DEFAULT | 1 | 0..2 | 0 | yes | master: permanent |

- cfg keys follow the cfg's CamelCase and cvars the console's prefix_snake, as every other row
  does. All cvars start with `fix_`, so `settings_before fix_` is retail rules.
- **The master row goes last in the table.** `settings_before fix_` applies rows in table order,
  and each per-fix row switches the master to Custom as it changes (below). With the master last,
  it ends on its own value from before, No.
- Help strings say what the fix changes, in the player's words. They don't name the issue: issue
  numbers stay out of what a player reads. The table's comment names it instead.
- The lifecycle column says how long a setting is meant to live (see "Retiring a setting").

### Switching to Custom

A per-fix row's `on_change` hook sets the master to Custom. That is what makes a console edit
take effect instead of being silently overridden.

**Trap: the replay borrow calls the same hook.** `Settings_Borrow` and `Settings_ReturnBorrowed`
(SETTINGS.CPP) both call `on_change`. A replay that borrows a per-fix value would switch the
player's master to Custom, which is not borrowed, so it is never given back and gets written
to `lba2.cfg`. Two ways out:

1. **Recommended:** SETTINGS.CPP keeps a flag while borrowing or returning and exposes
   `Settings_Borrowing()`. The hook does nothing while it is set. One flag, owned by the code
   that causes the problem, plus a case in `tests/settings/test_settings_borrow.cpp`.
2. No hook. The console prints a note when a per-fix cvar is set while the master is not
   Custom. Simpler, but the issue comment promised the switch to Custom.

The cfg reader does not fire hooks at boot (by design, see `Settings_Apply`'s comment). So a
hand edit of a per-fix key in `lba2.cfg` needs `RetailFixes: 2` as well. At boot, a non-default
per-fix key cannot be told apart from one kept on purpose under Yes or No. docs/CONFIG.md says
so next to the keys.

### Menu row

- `MENU_ID_RETAIL_FIXES` added to `AdvancedOptionMenu` (GAMEMENU.CPP), which takes it from 7
  rows to 8. **Check that 8 rows fit at 640x480**: no menu has more than 7 today. Capture it with
  the `ui` command at `--resolution 640x480 --fixed-dt 16`.
- Labels in MENU_LABELS.TSV, six languages. English is "Fix retail bugs: Yes / No / Custom". The
  other five read "original bugs: fixed / not fixed / custom", because a literal translation ran
  past the row at 640x480 (about 31 characters fit). Only the selected row scrolls a long label
  (the marquee in `DrawOneChoice`); unselected, it is clipped from the right, which would hide
  the value. Have the translations checked by someone who speaks each language.
- Selecting the row sets `RetailFix_NextMenuValue(master)` **through `Settings_Apply`**, so the
  setting is marked as set this run and persists. The Auto/Original camera row assigns its global
  directly (`FollowCamera ^= 1`); don't copy that.
- The cycle: Yes → No → Custom → Yes, with Custom skipped unless the master is Custom or
  `RetailFix_AnyCustom()`.

### Fix site

#759's change in `DoFoundObj` (INVENT.CPP) gains `RetailFix_On(RETAIL_FIX_FOUND_OBJ_WALK) AND` in
its condition. Each later fix is one enum entry, one row, one label-free help string and one `if`.

### Wiring

- `ConfigFile_SettingTable` (CONFIG_FILE.CPP) gets a case for `RetailFix_Settings`, which is
  what puts the rows in the recording header and the replay borrow.
- `RetailFix_ReadConfig` is called beside `FollowCam_ReadConfig` (CONFIG_FILE.CPP), and
  `RetailFix_WriteConfig` beside `FollowCam_WriteConfig`.
- `RetailFix_RegisterCvars` is called beside `FollowCam_RegisterCvars` (CONSOLE_CMD.CPP).
- CMake source lists. Watch the build-graph ratchet: a new module adds include edges, so measure
  with `LBA2_BUILD_TESTS=ON`, as CI does.

### Recordings

- Both rows are recorded, so a recording says which rules it ran under. A replay borrows them
  like any other setting.
- A recording made before a fix existed carries no line for it, and the replay runs on the
  player's value (Yes, by default). This follows
  [a missing field is not a value](../knowledge/decisions/a-missing-field-is-not-a-value.md):
  don't fill in "off". So **every fix PR re-runs the committed recordings**. #759 already did,
  with no change.

## Tests

| What | Where | Shows |
|---|---|---|
| `RetailFix_On`, `AnyCustom`, the cycle, for every master value | new host test in `tests/settings/` | the override and the menu logic, without the engine |
| a borrowed per-fix row leaves the master alone; returning it does too | `tests/settings/test_settings_borrow.cpp` | the trap above stays closed |
| #747 with the fix off, two ways: `fix_retail 0`, and `fix_retail 2; fix_found_obj_walk 0` | `tests/automation/test_found_obj_held_walk.sh`, new arms | off reproduces main (0 walked on both saves); on still passes |
| `settings_before fix_` ends on master 0 and each fix 0 | same fixture, or a small `tests/automation` one | retail rules from the console |
| every `fix_` row declares its value from before | `scripts/ci/check-settings-before.py`, extended from `CAM_PLAIN` alone to a second prefix | a new fix cannot forget `SETTING_BEFORE(0)` |
| 8 menu rows fit at 640x480 | `ui` capture, by eye | the row is reachable |
| committed recordings replay unchanged | the automation suite | Yes is the old behaviour for every recording without the fix |

Run the automation suite alone; other sessions share the machine.

## Docs in the same PR

- `docs/CONFIG.md`: the two keys, and that a hand edit needs `RetailFixes: 2`.
- `docs/CONSOLE.md`: the cvars.
- `docs/knowledge/decisions/`: a Decision, "a retail fix is a switch, and one row turns them all
  off", owned by the settings concept, citing #760. Run `make knowledge-check`.
- `CHANGELOG.md` [Unreleased]: the menu row, under the #747 entry #759 already has.
- **AGENTS.md Principle 3** says "Default builds should match original behavior". With fixes on
  by default, that is no longer true as written. Needs the maintainer's wording (see below).
- `INPUT_PLAN.md` still lists #508 as open; fix it while touching docs, or leave it to its own
  one-line PR.

## What the backlog needs

Checked against every open issue labelled `retail` or `changes-play` (2026-10-19). #759 builds
only what #747 needs, but the shape has to hold for the rest.

### Which bucket an issue goes in

- **A retail fix** is a bug the designers did not intend. It gets a `fix_` setting, is on by
  default, and falls under the master row.
- **An exploit fix** is a fix to a bug speedruns use. It is on by default too, but answers to a row
  of its own, **Fix retail exploits** (proposed in #818; `fix_exploits`, [EXPLOITFIX.H](../../SOURCES/EXPLOITFIX.H)),
  not the master row: No keeps the runs' tricks with every other fix still on. It has no setting per
  fix while it covers one; a second can bring them.
- **An enhancement** changes the game's design. It is off by default (AGENTS.md Principle 3),
  has its own setting, and is **not** under the master row.
- **A display option** only changes what is seen or heard and never a replay. It goes with the
  display settings, not with `fix_`.

Each issue that changes play says which bucket it is in before work starts. The `retail` label
alone does not decide it.

| Issue | What | Bucket | Shape |
|---|---|---|---|
| #747 | held direction stuck after the item popup | fix | one check (this PR) |
| #746 | running jump lost after a scene change or load | fix | one check at each: the take-off foot is kept over the scene change and the load (OBJECT.CPP), and the load arms the jump |
| #748 | Super Jetpack cannot turn while descending | fix | one check: the descent anim (`GEN_ANIM_ARRIMAGE`) turns despite its `ANIM_MASTER_ROT` |
| - | the magic overflow: the Protective spell's drain wraps the magic points round | exploit fix (decided 2026-12-23) | one check: the drain stops at 0 (EXTRA.CPP), under `fix_exploits` |
| #818 | stuck between an indoor stairway and the wall | fix | one check in DoAnim: a step into the wall from a slope goes along it. The strip stays reachable; pushing Twinsen out of it (the issue's solution B) would be an exploit fix |
| #423 | Discreet mode: rotation snaps on release | fix | one check; either suggested fix changes heading, so changes play |
| #749 | some penguin pickups set the count to 1 | fix | game-data fix, below: an override at the opcode (RETAILSCRIPT.CPP) |
| #750 | Wannie mines clover box respawns | fix | game-data fix, below: an override at the opcode (RETAILSCRIPT.CPP) |
| #751 | two clover boxes share one quest flag | fix | game-data fix, below: an override at the opcode (RETAILSCRIPT.CPP) |
| - | the Desert bazaar's holomap is sold without its flag | fix | game-data fix, below: an override at the opcode (RETAILSCRIPT.CPP) |
| #600 | Distance2D/3D overflow | port bug | not retail: restore the original, no setting (below) |
| #707 | one-brick skip at an outdoor scene boundary | fix (decided 2026-10-19) | two code paths, below |
| #538 | NPCs respawn on every outdoor crossing | enhancement (decided 2026-10-19) | two code paths, below: `scene_keep` |
| #745 | catching on wall corners | port bug and fix | the slide along forbidden ground was a port bug (#786), restored with no setting; at the corners of decor and along cliffs the 1997 code catches too: a step refused in DoAnimExt is taken along one axis (EXTFUNC.CPP) |
| #735, #144 | texture swim, terrain seams | display option | not `fix_` |
| #498 | a bat's height jumps | fix | one check, where a scene's objects are put back (`InitLoadedObjs`, OBJECT.CPP): it covers a clover leaf, a load and a kept scene |
| #59 | lava rock collision | unknown | no confirmed cause or retail check yet |

EPmager's checks of #746-#751 compared the DOS CD release and the 2022 release, so the CD side is the
one that counts. The rows marked "once the cause is known" still need the cause found in the
1997 source before calling them retail.

### Game-data fixes (#749, #750, #751, the Desert bazaar's holomap)

The bug is in the original life scripts, not in engine code, so the fix overrides game data.

- **A save keeps what a fix wrote.** Once a fix has set a quest flag or a count in a save,
  switching it off does not undo that. After #750's fix, the box stays gone even with the fix
  off. A setting changes the rules from then on, and "off is the original" holds for state
  written afterwards. docs/CONFIG.md and each fix's help string say so.
- **The data differs between releases.** An override names the scene, the object and the exact
  script bytes it expects, and does nothing when they don't match. A test runs it against every
  data set the Mac has (US CD, GOG Classic, GOG DOSBox, Steam).
- **When it applies.** Scripts are read when a scene loads. Either the override is applied at
  load, and a change takes effect at the next scene, or it intercepts at the opcode and takes
  effect at once. The first fix decides which, and the help string says it.

### Engine-library fixes

- **LIB386 cannot ask the game.** `scripts/ci/check-arch.py` enforces "LIB386 must not include
  SOURCES", so a retail fix there cannot call `RetailFix_On`. If one comes up, the library owns
  a plain flag for that fix, and RETAILFIX.CPP sets it whenever the effective value changes: on
  boot, on any change to the master or that fix's row, and on a replay borrow and return. No
  open issue needs this yet.
- **Check the original before calling a bug retail.** #600 looked like one and is not. The
  1997 `DISTANCE.ASM` (commit 333929a) squares with one-operand `imul`, so each square is the
  full 64-bit `edx:eax`, sums with `add`/`adc`, and takes `QSqr`, an integer square root of the
  64-bit value rounded down. The 1997 DOS executable (`LBA2.EXE` as GOG ships it) has the same
  instructions at file offsets 0x546e8 (2D) and 0x54703 (3D), each jumping to the `QSqr` at
  0x69ed8. (The 2022 Classic `TLBA2C.exe` has them too, at 0xa77d2 and 0xa780a, but it is not
  the reference.) The 32-bit overflow came in with the C port (d20cd465). So the fix restores the
  original and gets no setting: a 64-bit sum and an integer square root that rounds down like
  `QSqr`, not `sqrtl`, since `long double` is only a `double` on arm64 and can round up near a
  perfect square. Checked against the assembly with the equivalence harness in `tests/3D` on an
  x86 lane.

### Two code paths (#707, #538)

A setting works mechanically, but the original path has to stay alive and tested next to a
large new one. Buckets, decided 2026-10-19:

- #707 is a **fix**: nobody designed a one-brick skip. It gets a `fix_` setting, on, under the
  master row, even though the new crossing is a separate path. Built as `fix_outdoor_crossing`:
  `DoAnimExt` (EXTFUNC.CPP) lets Twinsen walk to an edge a change-of-scene zone leads over, and
  `GereZoneChangeCube` (OBJECT.CPP) puts him where the step past it ends in the next scene; the
  arithmetic is in SCENE_EDGE.H. An edge that leads nowhere holds him as before. Off, both run as
  they did.
- #538 is an **enhancement**: respawning on a crossing is how the engine was built to work.
  Its own setting, off by default, outside the master row. Built as `scene_keep`
  (the setting in `SCENEKEEP.CPP`, the scenes kept by `ChangeCube` in `OBJECT.CPP`): a scene
  left through a zone is kept with the save's own scene code (`SaveContexteScene`) and resumed
  with the load's, unless a game variable its scripts read changed while it was away. Outdoor
  edges only; `scene_keep_indoors` adds doors, which change play (a room no longer resets on
  the way back in). Off, `ChangeCube` runs as it did.
- If it gets a setting, the original path keeps its own fixture. #707 notes that moving the
  arrival point makes every later position differ in a recording that crosses a boundary, so
  the setting off has to replay the committed recordings unchanged.

### What "retail rules" covers

The master row turns off retail fixes. It does not turn off enhancements that change play,
because those have their own settings outside it. So "Fix retail bugs: No" is not the whole of
retail rules once a play-changing enhancement exists. A watermark or an Original preset has to
check every setting that changes play, not just this row. Nothing to build now; just don't
describe the row as more than it is.

## Retiring a setting

Feature flags are usually sorted by how long they are meant to live, and only the short-lived
kind gets a plan for removal. Here there are three kinds:

- **Experiments** (`cam_zone_anchor`, the HUD flags) are meant to be retired. Each names the
  issue that decides it when it is added.
- **Enhancements** are permanent: being opt-in is the point.
- **Retail fixes** are permanent too. Principle 3 says the original stays reachable, and
  removing a fix's switch makes it unreachable for that bug. Baking one in is a decision about
  that principle, stated in its PR with what still reaches the original.

What a removed row leaves behind today:

- `lba2.cfg`: the writer updates keys in place, so an old key stays as a line nothing reads.
  Harmless.
- Recordings: a recording carries every setting. One made with the setting off, replayed on a
  build without the row, reports it as absent and runs on the baked value, so it may diverge
  with only a generic message. This is the one that matters.
- Console scripts and fixtures that set it fail with an unknown cvar. Loud, which is good.
- Saves: what a game-data fix wrote stays, whatever the setting says.

Build nothing for this until the first real removal. Then add a list of retired settings to
SETTINGS.CPP, each with its key, the value it was fixed at and the version. With it, a replay
of a recording carrying the key at another value says "recorded with fix_x off; removed in
0.15, this replay will differ", the console says the setting is retired and what it is fixed
at, and docs/CONFIG.md gets a "Retired settings" section.

## Out of scope

- #745's slide along forbidden ground (no setting; the CD release's behaviour), #511 (restored retail).
- The watermark (EPmager's point 4), and presets (#733, which will reuse the same "show the
  match, or Custom" idea). A later Original preset is `settings_before` over everything, with
  this master at No.
- Retrofitting past fixes: last session's audit found no merged fix that changes play against
  retail apart from #511. The rest are port bugs, undefined behaviour or presentation.

## Answered by the maintainer (2026-10-19)

1. **Principle 3** is reworded as suggested: "New behaviour that changes the experience is opt-in.
   A fix to a bug the original has is on by default and can be switched off; the original stays
   reachable."
2. **Names** as above: `RetailFixes` / `fix_retail`, `RetailFix<Name>` / `fix_<name>`.
3. **Switching to Custom:** the `Settings_Borrowing()` flag in SETTINGS.CPP.
4. **The bucket rule** as written, with #707 a fix and #538 an enhancement.

## Order of work

1. Rebase `fix/found-obj-held-walk` onto main (it is two commits on an older main).
2. Settings flag and its borrow test. Pure, so it lands first.
3. RETAILFIX module, rows, wiring, host test.
4. Fix site in INVENT.CPP behind `RetailFix_On`.
5. Menu row and labels; capture at 640x480.
6. Fixture arms, settings-before check, full suite.
7. Docs, knowledge Decision, `make knowledge-check`, then `graphify update .` and
   `make knowledge-graph`.
8. Format with the CI's clang-format (Docker), then push to #759 and mark it ready.
