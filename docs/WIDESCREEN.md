# Widescreen and HD

The engine was authored for a fixed 4:3 framebuffer (640×480, 8-bit paletted). It now draws at any size from 640×480 to 1920×1080: a wider frame shows more of the world, a taller one shows the same view in more detail, and the interface grows with it. SDL scales the finished frame to the window. This page describes that as it is built, and names [what is left as a choice](#what-is-left). It began as the working plan for [issue #45](https://github.com/LBALab/lba2-classic-community/issues/45); the phases keep their numbers, because the code and other pages name them.

At 640×480 everything draws as the original did, whatever the settings below say.

## Two coordinate spaces

The 640×480 number meant two unrelated things, and most of the work was separating them.

| Space | What it is | How it grows |
|-------|-----------|--------------|
| **Render space** | The framebuffer, `ModeDesiredX × ModeDesiredY`: projection, sort tree, bricks, cinema bars, clears, allocations. | With the resolution. Every site reads `ModeDesiredX/Y`. |
| **UI space** | The authored 2D layout: menus, inventory, holomap, dialogue, save screens, counters, pictures, bitmap fonts, placed by the pixel on 640×480. | By a canvas: [SOURCES/UI_CANVAS.CPP](../SOURCES/UI_CANVAS.CPP), 960×540 on a screen 3:2 or wider and 640×480 on any other, as large as fits. With `UiScale` at 0 it is centred at its authored size. |

## Target behaviour

- **First launch auto-detects.** With no `--resolution` flag and no saved `lba2.cfg` resolution, the engine reads the primary display's aspect and boots a widescreen render size at the original 480 height (for example 848×480 on a 16:9 monitor), fullscreen by default (the shipped cfg template carries `DisplayFullScreen: 1`). A 4:3 display keeps 640×480.
- **The player stays in control.** The auto choice is re-derived each launch, never persisted, so it follows a monitor swap. Any explicit choice overrides it and sticks: the Display options submenu, the `resolution` console verb, or `--resolution` all write `lba2.cfg`. Reverting to 640×480 (Original) is one toggle in the Display menu.
- **Precedence: `--resolution` CLI > `lba2.cfg` ResolutionX/Y > auto-detect > 640×480.** A headless/dummy driver or a failed display query falls back to 640×480, which is why the test harness (always pinned to `--resolution 640x480`) is unaffected.
- **No forced 16:9 cap.** A display wider than 16:9 renders at its true aspect up to the engine's maximum width (1920); height stays at 480. The render-space work supports arbitrary width, and SDL letterboxes/pillarboxes the framebuffer to the physical display.

## What grows, and by what

| What | Rule | Setting | Test |
|---|---|---|---|
| Exterior 3D | The focal grows with the height, so the vertical view is the 1997 one and only the horizontal widens | `ExteriorFov`, `gfx_fov` | |
| Rain, splashes, particles, the stars of a hit | Their strokes are as many 1997 pixels thick as ever: a streak of rain is 2 pixels at 1080 lines, a particle 5. Indoors they follow the interior view | `ExteriorFov`, `gfx_fov` | [test_effect_strokes.sh](../tests/automation/test_effect_strokes.sh) |
| Interiors | The whole room is scaled by the height; models gain the detail, bricks and sprites are the 1997 pixel art enlarged | `InteriorView`, `gfx_iso_view` | |
| The new menu | The canvas, always | | [test_menu_size.sh](../tests/automation/test_menu_size.sh) |
| Dialogue and its choices | The canvas. Lines hold fewer letters than unscaled, so a long text can take more pages; the scale is recorded for that reason, and a recording from before it replays unscaled | `UiScale`, `gfx_ui_scale` | [test_dialog_size.sh](../tests/automation/test_dialog_size.sh) |
| Inventory, behaviour menu | The canvas, each drawn whole every frame, its bodies projected at the screen's resolution | `UiScale` | [test_inventory_size.sh](../tests/automation/test_inventory_size.sh) |
| Holomap | `Holo_X`, `Holo_Y` and `Holo_Size` put the 640×480 it is authored on where the canvas is. Globe, arrows and Twinsen are projected at the screen's resolution; an island's map is a picture, enlarged nearest-neighbour | `UiScale` | [test_holomap_size.sh](../tests/automation/test_holomap_size.sh) |
| Magic slate | As an island's map: picture, page and roll through `Holo_*`, the arrows on the canvas | `UiScale` | [test_slate_credits_size.sh](../tests/automation/test_slate_credits_size.sh) |
| What play shows: counters, words over a head, item found or used, "Pause", radio portrait | The canvas, in a layer of its own (`PlayInk`) painted over the presented frame, since the scene is dirty boxes put back from `Screen` | `UiScale` | [test_play_size.sh](../tests/automation/test_play_size.sh) |
| End credits | The text as what play shows; the people's focal grows with the height | `UiScale` | [test_slate_credits_size.sh](../tests/automation/test_slate_credits_size.sh) |
| Dialogue pictures, slideshow, startup logos | The largest uniform scale that fits, never cropped or distorted (`Video_ComputePictureRect`, #429) | `PictureSize`, `gfx_picture_size` | [test_ui_pcx_fit.sh](../tests/automation/test_ui_pcx_fit.sh) |
| Movies | The same fit, or the 1997 centred size | `VideoFullScreen` | `tests/video_fit` |

All of these are on by default. [GFX_OPTIONS.md](GFX_OPTIONS.md) describes each for a player.

**The canvas.** Its scale is not only whole steps: twice at 1920×1080, 1.33 times at 1280×720. Fills are drawn at their size into the frame. What is drawn a pixel wide (letters, frames, arrows) is captured at 1x and enlarged: into the frame at a whole step, and painted over it as it is presented in between, each source pixel an exact square. Letters drawn again as they change shade replace the ones before them (`Ink`'s `again`), and `Canvas_Sink` puts the part a growing box covers into `Log` first.

**Movies.** The `VideoFullScreen` "Movie Size" flag now selects the 320×200 upscale policy in `SOURCES/VIDEO_FIT.H`: **fit-to-screen (default)** scales by the largest uniform factor that fills the frame, then pillar/letter-boxes, so it is aspect-preserving (not the distorting stretch the earlier note warned about); **original** keeps the legacy centred 2× letterbox (PR #226). Both are byte-identical at 640×480 (fit factor exactly 2.0), so the ui_video golden holds either way; pinned by `tests/video_fit`. Two findings drove the design. First, the FMV sources are genuinely full-frame 320×200 with no baked-in bars (checked INTRO plus SENDELL/BALDINO/CRASH; picture reaches source rows 0..199), so fit shows real picture edge-to-edge rather than scaling up bars. Second, engine cinema mode draws 40px top/bottom bars (`GLOBAL.CPP:62`), which *original* matches (letterbox continuity with in-game cutscenes) but *fit* does not (its bars become side pillars). Fit is the default regardless: the bigger undistorted picture was judged the better out-of-box widescreen experience, with original one toggle away for the matched-letterbox look. Do not flip the default without revisiting that call.

## What is left

Nothing here keeps a player from HD. Each is a choice or a limit, not a step under way.

- **The 1997 menu's own pages** keep their 640×480 size, centred. The new menu, the default since December 2026, is the one that grows; the original stays as it was.
- **Bricks and interior sprites are enlarged pixel art.** Smoothing them (xBR / EPX) is an experiment, [#316](https://github.com/LBALab/lba2-classic-community/pull/316).
- **`GpuScene`**, experimental and off by default, does not draw the interior view's room; the software room does.
- **The keep-or-revert question** after the console's `resolution` command, and the mouse pointer, are drawn at 1x.
- **The 16-bit Z-buffer** (`Fill_ZBuffer_Factor`) is tuned for the 4:3 frustum. Distant geometry could Z-fight at HD; nobody has reported it, and it has not been measured.
- **1920×1080 is the largest frame** (`ADELINE_MAX_Y_RES` sizes the row tables). A larger display gets that frame scaled by SDL.

## How it was built

### Phase 0: research

[WIDESCREEN_PROJECTION_AUDIT.md](WIDESCREEN_PROJECTION_AUDIT.md) mapped every 4:3 assumption in the projection path. The hardcoded projection origin (`320, 240`) was the main one; the brick clips in `GRILLE.CPP` had been missed; cube culling works in world space and needed nothing.

### Phase 1: projection capture

A side channel that records every projection event of a run, as text or one digest: [CONTROL.md](CONTROL.md#projection-capture), with the baselines in [tests/projection/](../tests/projection/). The hashes at 640×480 had to hold through everything after it.

### Phase 2: projection correction

Eight call sites in four files moved from literals to `ModeDesiredX/Y` (#199, #200, #201). Two carry shims that are part of the iso grid, not of the frame's centre: `Map2Screen`'s `-32` and `-14`, and `SetIsoProjection`'s `-9`. They move together or the interiors come apart.

### Phase 3: a wider framebuffer

The world centres and fills a wider frame. The 768×480 projection baselines are its regression net.

### Phase 4: fullscreen and runtime resolution

`Res_LoadBootDimensions` ([SOURCES/RES_SWITCH.CPP](../SOURCES/RES_SWITCH.CPP)) picks the size at startup, by the precedence in [Target behaviour](#target-behaviour). It runs twice, for `MainBuffer` (`PERSO.CPP`) and for `Log` and `Screen` (`INITADEL.C`), and the two must agree, so the video subsystem comes up before the first. `DisplayFullScreen` is a setting of its own. Changing the resolution in play is in [RUNTIME_RESOLUTION.md](RUNTIME_RESOLUTION.md).

### Phase 5: the UI in a wider and a taller frame

Every 2D surface was moved off the literals (#213 to #228, #260, #289, #291, #310), first across and then down. This placement is what `UiScale` 0 and the 1997 menu use.

Two macros in [`SOURCES/UI_LAYOUT.H`](../SOURCES/UI_LAYOUT.H), both read live (never cache; they must survive a runtime `Res_Switch`) and both `0` at `ModeDesiredY == 480` so every site is behaviour-preserving at the classic resolution:

- `UI_VCENTER_OFS = ((S32)ModeDesiredY - 480) / 2` where `ModeDesiredY > 480`, else `0`, to float the canvas to the vertical middle.
- `UI_VBOTTOM_OFS = (S32)ModeDesiredY - 480` where `ModeDesiredY > 480`, else `0`, to pin to the bottom edge.

Both clamps matter: without them a 200- or 240-tall framebuffer gives a negative
offset, and the reason that is worse than a UI drawn off the bottom is below.

Each surface's anchor mode mirrors how it reads on the 4:3 canvas:

| Surface | Site | Anchor |
|---|---|---|
| Menus, save screen, ask-choice list | `GAMEMENU.CPP` (`DrawGameMenu` both branches, `Y_START_CHOICE`, `SAVE_THUMB_Y`, save title, current-save preview box) | centre |
| Menu mouse hit-test | `GAMEMENU_MOUSE.CPP` (`GameMenuHitTestRow`) | tracks the draw (see note) |
| Holomap planet | `HOLOGLOB.CPP` (`PLANET_CENTREY`, the three `CENTERY` sites) | centre |
| Holomap name strip | `MESSAGE.CPP` (`HoloWinDial`) | bottom |
| Dialogue box | `MESSAGE.CPP` (`NormalWinDial`, `BigWinDial`) | bottom, already correct via `ClipWindowYMax`; no change |
| End-game / pcx-message text | `MESSAGE.CPP` (`DialLetterboxInset`, `DialLetterboxInsetY`) | confined to the backdrop, fitted or centred (`Video_ComputePictureRect`) |
| Inventory wheel, slate, found-object | `INVENT.H` (`INV_TOP_OFFSET`), `INVENT.CPP` (slate `PLAN_Y0`/`L_Y0`/`R_Y0`, `FOUND_Y*`) | centre |
| Action (behaviour) menu | `COMPORTE.CPP` (`CTRL_Y0`/`CTRL_Y1`) | centre |
| HUD (life, magic, coins) | `OBJECT.CPP` | corner/edge, already correct |

### Where the rule lives, and why the two axes differ

Both halves of the placement rule are now in [`SOURCES/UI_LAYOUT.H`](../SOURCES/UI_LAYOUT.H),
with a host test in `tests/ui_layout/` that CI runs on every platform. The
horizontal anchor has two names there, because 2D surfaces are placed in two
different ways. `UI_CENTER_X` is the same `ModeDesiredX / 2` the centred sites
spelled inline; the game menu uses it, the other centred surfaces still spell it
out. `UI_HCANVAS_OFS` is where the authored canvas starts, for the surfaces laid
out as one 4:3 block rather than centred: the inventory and the letterboxed
dialogue box.

The axes are deliberately not symmetric, and the asymmetry is the part worth
knowing before touching either:

| | Above the canvas | Below the canvas |
|---|---|---|
| X, centred content | centres on the framebuffer | still centres on the framebuffer; wide panels hang off both edges and `SetClip` trims them |
| X, block-anchored surfaces | canvas origin, `(ModeDesiredX - 640) / 2` | falls back to the canvas-left origin, never a negative offset |
| Y | centres, or pins to the bottom | falls back to the canvas-top origin, never a negative offset |

Both clamps exist for the same reason, and it is not symmetry for its own sake. A
negative coordinate reaches the row lookup `TabOffLine[]`, which `BackupAngles`
and the pixel-shift macros index without a bounds check, so it is a write outside
the framebuffer rather than a draw off the edge of it. The frame corner copies
indexing outside `Log` in the sub-640 modes came from exactly that, on the X side.

What must **not** be clamped is the centre anchor. Anchoring the canvas rather
than the framebuffer for centred content puts the centre at 320, off the right
edge of a 320-wide framebuffer: the menu highlight bar starts at x=45 and runs
past the right edge, and the item text goes with it. That was captured at 320x240
and reverted, and the host test pins it so it cannot come back.

So the two answers are not in tension, they belong to different kinds of surface.
Centred content stays on the framebuffer centre and is trimmed by `SetClip`; the
negative left edges it produces (`-115` for the 550-wide menu bar, `-150` for the
620-wide keybinding panel) are clipped, not written. A surface laid out as a whole
authored block uses the clamped canvas origin, so its left edge stays on screen.
Below the canvas the block still runs past the right edge, which no offset fixes
without scaling the art.

The smallest resolution is 640x480, so nothing lands below the canvas now; the rules are kept for the sizes the engine once offered there.

The smallest resolution is 640x480, so nothing lands below the canvas now; the rules are kept for the sizes the engine once offered there.

A menu's mouse hit-test (`GameMenuHitTestRow`) is a separate copy of its drawing's layout: when one moves, so must the other.

### Phase 6: regression

Held on each PR rather than by a pass at the end: [Testing posture](#testing-posture).

### Phase 7: native HD

What a taller frame needed, beyond a wider one:

- **Correct above 480 rows.** The terrain horizon, the holomap's Z-buffer bounds and the clip window a save carries (#262), the exterior near clip (#342), and the actors' shadows (#443), which were each held to 480 lines.
- **The view.** The projection's focal was constant, so a taller frame showed more world above and below: a smaller Twinsen, the far edge of the sky's plane, and map seams the 4:3 frame had hidden. A letterbox, a closer camera, a larger sky and wide-only resolutions were weighed. What was built is the focal growing with the height (`ExteriorFov`, #734), which keeps the 1997 vertical view, and the interior view for rooms. `gfx_fov 0` shows the open view. The Auto camera's own recompose (#343) was retired for it.
- **The interface.** The new menu's canvas, taken by the rest of the UI a surface at a time (#1075, #1076, #1078, #1080, #1082), then the slate and the end credits.
- **The fillers at full width.** **Swept at 1920 — de-risked** (2026-05-29). Captured a 6-scene polyrec corpus at 1920-wide and replayed it under ASan+UBSan and ASM-vs-CPP. No overflow, no out-of-bounds across ~24k full-width draw calls (the feared accumulator overflow does not occur). ASM↔CPP equivalence degrades from bit-exact (640) to **118/1,966,080 pixels = 0.006%** (1–2px edge rounding on a few triangles through the FPU slope path — the long-double/x87 precision class, not overflow); cosmetically invisible. Practical consequence: the 640 ASM-equivalence corpus can't be extended to 1920 without tolerancing or pinning FP, but the fillers render correctly at HD width.

## Testing posture

**Protected** — every routing PR ships with a 640×480 byte-identical contract:

- `host_quick` includes a unit test for every newly-extracted pure-math layer (`test_image_load` for the bitmap helpers, `test_ambiance_balance` for the pan/volume math). 12/12 host tests in CI.
- The `ui_*` capture-based regressions (`ui_holomap`, `ui_holoplan`, `ui_inventory`, `ui_video`) each pin one UI surface byte-identical to its 640×480 golden. Run via `bash tests/automation/test_ui_*.sh` with `LBA2_GAME_DIR` set. The inventory, dialog, and menu-options goldens are captured with `ui --black-bg <verb>` (CONSOLE_CMD.CPP), which clears the framebuffer to black before the UI draws, so each golden is a cleanroom UI-only frame rather than UI composited over a live (and FoV-sensitive) 3D scene. Surfaces where the scene is the test (`found-object`) keep the live render.
- Per-PR visual A/B at 768 + 1024 lives in PR descriptions as embedded screenshots.

**Partial wide-width coverage** — `test_ui_inventory_wide.sh` and
`test_ui_menu_options_wide.sh` render those two surfaces at 768×480 and assert that
the centred 640×480 crop of the wide capture is byte-identical to the existing 640
golden (`ui_compare_wide` in `lib.sh`). No per-resolution goldens; the 640 golden
stays the single source of truth, which keeps the test honest against future
projection or UI changes.

**Tall coverage.** `test_ui_menu_options_hd.sh` and `test_ui_menu_options_uhd.sh`
run the same comparison at 1280×720 and 1920×1080. They exist because 480 was the
tallest frame anything asserted against: `ui_compare_wide` already took a
resolution argument, but every caller passed a 480-tall one, so nothing exercised
the vertical float at all. Adding 3 lines to `UI_VCENTER_OFS` leaves the 640 and
768 fixtures green and turns both of these red, which is the coverage they add.
1080 is worth its own rung as the `ADELINE_MAX_Y_RES` boundary, where the float is
300 lines rather than 120.

`menu-main` is deliberately not covered above 640 at any height. It composites over
the live sky rather than `--black-bg`, and a taller or wider frame shows more of
that scene: the crop differs by ~133k pixels at 768×480 before anything about the
UI has moved. Only the cleanroom captures can be compared this way.

**Still not protected** at wider widths, beyond the size tests in the table above:

- Dialog. The dialog text strip is full-framebuffer-width by design (it scales with
  the render width and text reflows within it), so a fixed centred-crop test against
  a 640 golden doesn't apply. Whether to convert it to a centred 640-strip is a
  separate design call.
- `holomap`, `holoplan`, `menu-main`, `video`, `found-object`. These don't have wide
  tests yet — some have natural fade-to-black backdrops (`holomap`, `video`) and
  should be cheap to wire up; `found-object` composites the hero+item over the live
  scene by design, so its golden carries FoV-sensitive content and isn't
  centred-crop-friendly.
- The projrec harness has a `corpus_768x480.projrec.hash` baseline committed under
  `tests/projection/baselines/`, but it's not part of `make test` and was not
  exercised on any C2 routing PR in this campaign.
- B5 (game-over `SetProjection`), B6 (venetian-blind reveal), and the menu
  stretch-BG path have zero automated coverage at any width — they were re-anchored
  without a capture verb.

Routing PRs touching a covered surface (inventory, menu-options) will fail
`*_wide.sh` automatically if the centring breaks. For the other surfaces, the rule
of thumb still holds: visuals at 768 + 1024 belong in the PR body, and the next
person on the branch should re-eyeball them before merging.

## UI strategy: C1 vs C2

Two ways were set out for the UI, and other pages use their names. **C1** keeps the 640×480 layout and centres it in the frame. **C2** draws it into a 640×480 buffer of its own and scales that when presenting. What Phase 5 shipped was called C2 at the time, as in [WIDESCREEN_HARDCODED_DIMS_AUDIT.md](WIDESCREEN_HARDCODED_DIMS_AUDIT.md), but is closer to C1. The scaled buffer was never built: the canvas lays the UI out again in a room that suits the screen, and enlarges only what is drawn in pixels.

## What does not need to change

- **The assembly.** Every `.ASM` source is commented out in the active `CMakeLists.txt` files; the shipping binary is 100% C++ on every platform. The C++ blit and filler path in `LIB386/SVGA/` and `LIB386/pol_work/` already uses `ModeDesiredX` for stride. `SOURCES/COPY.CPP` is a dead reference file (entirely inside a comment block), and `SIZE_VIDEOLINE` in `LIB386/H/FILLER.H` is an ASM-only equate. The only assembly that matters is in `tests/`, for equivalence checking.
- **The save format.** `MAX_PLAYER` (`SOURCES/DEFINES.H`) is intentionally kept keyed to the literal `640*480` rather than the render resolution — it partitions the `BufSpeak` buffer, and a silent slot-count change would walk off the end of it. Widening the framebuffer must not change the save-slot count.

## The `feat/widescreen-deck` branch

There is an existing branch, `origin/feat/widescreen-deck`, that adds Steam Deck widescreen. It is **not a viable base** to build on:

- It has no merge base with `main` (the repo was re-rooted after it forked).
- It hardcodes the Steam Deck's 768×480 ratio everywhere as literal `+64` / `767` / `384` — no constants, no toggle.
- It mixes in unrelated changes that look like search-and-replace overreach: a `-0x8000 → 0x8000` projection-sentinel flip in `LIB386/OBJECT/AFF_OBJ.CPP` (which would stop off-screen geometry being culled), and a `RealShifting` change in `SOURCES/PERSO.CPP` (conveyor-belt speed, a world-space value, not a pixel value).

It is still useful as a **call-site map** — its diff touches most of the render-space and UI-space sites the phases above have to address, and the Phase 0 audit confirmed it found the same `GRILLE.CPP`, `SORT.CPP`, and cinema-bar sites. Re-implement against current `main` using the constants, do not rebase the branch.

## How to test a wider build

**Preferred (any existing build):** pass `--resolution WxH` at launch. No rebuild needed; the framebuffer is sized at startup.

```bash
./build/SOURCES/lba2cc --resolution 768x480 --game-dir /path/to/data
./build/SOURCES/lba2cc --resolution 1280x720 --game-dir /path/to/data
```

Range `640x480` – `1920x1080`, width must be a multiple of 8 (matches the historical `RESOLUTION.H` static check). Omit the flag for the compile-time default (`640x480` unless overridden at configure time). Useful for sweeping width-dependent bugs across many candidate resolutions from one binary — see [WIDESCREEN_HARDCODED_DIMS_AUDIT.md "How to sweep"](WIDESCREEN_HARDCODED_DIMS_AUDIT.md#how-to-sweep-for-alignment-class-sibling-bugs).

**Compile-time alternative (when you specifically want a different default):** build with an overridden `RESOLUTION_X`. Pass it to **both** the C and C++ flag sets — `SOURCES/INITADEL.C` is C and the rest of the engine is C++; overriding only one produces a build where the two halves disagree on the framebuffer size.

```bash
cmake -B build-wide -G Ninja -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_C_FLAGS="-DRESOLUTION_X=768" \
    -DCMAKE_CXX_FLAGS="-DRESOLUTION_X=768"
cmake --build build-wide
./build-wide/SOURCES/lba2cc --game-dir /path/to/data
```

`RESOLUTION_X` must be a multiple of 8 (compile-time check in `LIB386/H/SYSTEM/RESOLUTION.H`).

Regenerate the wide projrec baseline against a wide build:

```bash
LBA2_BIN=build-wide/SOURCES/lba2cc \
    LBA2_GAME_DIR=/path/to/data \
    LBA2_PROJREC_WIDTH=768 \
    bash scripts/dev/regen_projrec_baselines.sh
```

`LBA2_PROJREC_WIDTH` must match the binary's compiled `RESOLUTION_X`; the same env var drives the test (`bash tests/automation/test_projection_corpus.sh`).
