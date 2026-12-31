# Camera internals

How the camera works in the engine: the interior and exterior paths, `CameraCenter`, camera zones, and the Auto camera (`FollowCamera`, a community addition). What a player sees and the settings they can change are in [CAMERA.md](CAMERA.md). How the camera is tested is in [TESTING.md](TESTING.md#8-camera-fixtures-testsautomation-local).

## Low-level camera ([LIB386/3D/CAMERA.CPP](../LIB386/3D/CAMERA.CPP))

| Function          | Role                                                                                  |
| ----------------- | ------------------------------------------------------------------------------------- |
| `SetPosCamera`    | Sets `CameraX`/`Y`/`Z` and applies rotation matrix via `SetCamera`                    |
| `SetAngleCamera`  | Sets `CameraAlpha`/`Beta`/`Gamma`, rebuilds `MatriceWorld`, recomputes light          |
| `SetFollowCamera` | Sets target, angle, and zoom; inverse-rotates to compute actual camera world position |
| `SetTargetCamera` | Computes angles to look at a target point from the current camera position            |

All functions live behind `extern "C"` and are shared by both interior and exterior code.

## Interior (isometric)

- Projection: `SetIsoProjection` / `LongProjectPoint`: no perspective divide, fixed camera orientation.
- `PtrProjectPoint` calls `LongProjectPoint` directly ([SOURCES/INTEXT.CPP](../SOURCES/INTEXT.CPP)).
- Camera position is `SetPosCamera(StartXCube * SIZE_BRICK_XZ, ...)`, aligned to the tile grid.
- **Smooth follow:** when the hero goes off-screen, the main loop moves `StartXCube` / `StartZCube` half way toward the hero's brick each frame (`MainLoop` in [SOURCES/PERSO.CPP](../SOURCES/PERSO.CPP)).
- Enter (`I_RETURN`) recentres by snapping to the hero's tile.
- **Interior follow** (`cam_interior`, `FollowCamInterior`, off by default; contributed by SIN): the view follows the hero's own position every frame (`FollowCamIsoGlide`, called just before `AffScene`), not a tile corner. The tile `Start*Cube` still steps, by `FollowCamIsoStep` (half the gap, never past the hero), because the brick window is walked from it. The camera itself stays on the tile's corner: the hero's distance from it becomes a shift in whole pixels ([SOURCES/FOLLOWCAM_MATH.H](../SOURCES/FOLLOWCAM_MATH.H), pinned against `LongProjectPointIso` by `tests/camera`) that `FollowCamIsoCentre` adds to the projection centre (`Init3DView` goes through it, so menus that restore the view keep it) and `Map2Screen` adds to the brick lattice (`FollowCamIsoPan`). The pan changes only with the bricks: on the glide's frame, on any full `AffScene` (`FollowCamIsoBricksRedrawn`), and when `CameraCenter` moves the tile. Otherwise `Init3DView` and `CameraCenter` put back the pan already on screen, because the game's modal loops (a dialogue showing the item just used, the inventory, a found object) call them while drawing objects over bricks they do not redraw; a pan read afresh there moved the actors with a running blend and left the room where it was. Moving the camera between tiles instead shifts the picture by the same amount on paper, but each projected point then rounds its own fraction of a pixel with the eye's while the bricks round the eye's alone, so doors, sprites and sprite clip windows wobble a pixel against the walls as the view pans. When a camera zone or the labyrinth mode takes the view or gives it back, or one zone's shot replaces another's (`FollowCamIsoShotTookView`, from `SetZoneCamera`), the shown view blends from where it was to the new one with the exterior blend's curve (`iso_view_note_owner`), for 6 ms a pixel of the distance between `cam_shot_blend_ms` and 1.5 s (`FollowCamIsoGlideMs`), so a long hand-over is not crossed at several times walking speed; it lands exactly on the designer's shot. Only a view a frame has drawn since the last cut is blended from: a room that opens inside a camera zone gets the zone's shot on its first tick, before anything shows the follow's view; with the follow off there is no blend, and the classic camera cuts as it always has. Every `CameraCenter` other than flagbeta 0, and every scene change (`ChangeCube`, which a door enters with flagbeta 0), drops the eye back onto the tile and ends any blend (`FollowCamIsoGlideReset`); when the follow owns the view, such a cut also puts the tile on the hero's own brick (`iso_view_snap_tile`) instead of the few bricks ahead of him a scene load aims at, which the step would otherwise walk over the first frames. A camera zone, the labyrinth mode or an eye more than `FOLLOW_CAM_ISO_LAG_CUT` from its tile is a cut, not a pan; the tile step asks the pan's own question (`FollowCamIsoOwned`), so the labyrinth keeps the classic margin camera. The tile follows him across, not up or down: when a lift or a fall carries the eye that far from it, the tile goes to his brick in that frame (`iso_view_snap_tile`), which moves nothing on screen. It moves the view and the tile `Start*Cube` (which saves store, as the classic recentre always has), nothing in the world: a recording replays with the same world hash with it on or off. Fixture: `tests/automation/test_camera_interior_follow.sh`.
- **Where the interior follow looks** (`cam_interior_look`, `FollowCamInteriorLook`, 0 for the middle): toward a corner of the picture, with the eye (the hero) on the other side of it, as shares of its width and height (`FOLLOW_CAM_LOOK_*`, `FollowCamLookShareX` / `Y`), so a corner is the same place at every size. The shares keep his whole body on the screen and above the dialogue box. It adds pixels to the same pan and nothing else: the eye, the tile and its step are the middle's, and the whole cube is drawn, so every room can be panned that far. A blend carries the place with the eye, and a change of place starts one as a change of owner does (`iso_view_note_owner`), whoever made it: the right stick (`FollowCamIsoStick`), the centre key (`FollowCamIsoToMiddle`), the menu or the console. One the player picks takes `FOLLOW_CAM_LOOK_MS`, and one that comes with a change of owner has the length of a shot's glide. It is the middle whenever the player is not the one the view is for (`iso_view_can_look`): a camera zone's shot, the labyrinth, a cutscene, a script's view of another object; the last is a cut, as the change of object is. Fixture: `tests/automation/test_camera_interior_look.sh`.

## Exterior (perspective)

- Projection: `SetProjection` / `LongWorldRotatePoint` + `LongProjectPoint`: full perspective with far clip, field of view (`ChampX`/`ChampZ`) and fog.
- `PtrProjectPoint` world-rotates, then projects ([SOURCES/INTEXT.CPP](../SOURCES/INTEXT.CPP)).
- The camera is set with `SetFollowCamera(VueOffsetX, VueOffsetY, VueOffsetZ, AlphaCam, BetaCam, GammaCam, VueDistance)`, initialised by `Init3DExtView` ([SOURCES/EXTFUNC.CPP](../SOURCES/EXTFUNC.CPP)).

### View parameters

| Global           | Role                                          | Default                                      |
| ---------------- | --------------------------------------------- | -------------------------------------------- |
| `AlphaCam`       | Elevation angle                               | `DefAlphaCam[VueCamera]` (300 or 530)        |
| `BetaCam`        | Horizontal rotation                           | Computed from hero `Beta`                    |
| `GammaCam`       | Roll (usually 0)                              | `DEFAULT_GAMMA_CAM` (0)                      |
| `VueDistance`    | Zoom / distance                               | `DefVueDistance[VueCamera]` (10500 or 17000) |
| `VueOffsetX/Y/Z` | Camera target (world coords)                  | Derived from hero position + `Rotate`        |
| `AddBetaCam`     | Camera rotation as an offset from the hero's facing | 0; see below                           |

### AddBetaCam, and why the camera has two owners

`BetaCam` is a **world** angle: the view's yaw, which everything downstream renders from. `AddBetaCam` is an offset **from the hero's facing**. One rule ties them:

```
BetaCam = (2048 - (AddBetaCam + heroBeta)) & 4095
```

The rule is what the camera is aimed *by*, not an invariant. It holds the instant something aims the camera at the hero and while the Auto camera is converged. The classic camera keeps whatever angle it was left with, and a loaded save restores an angle that need not satisfy it.

In the original game `AddBetaCam` only holds quarter turns: `I_CAMERA` adds 1024, and the Life opcode `LM_CAMERA_CENTER` sets `num * 1024`. The Auto camera reuses it for continuous orbit, so it now holds any value.

The Auto camera re-evaluates the rule every frame it runs, so **code that writes `BetaCam` without also updating `AddBetaCam` creates a difference the Auto camera reads as catch-up owed, and spends.** The hero turning under a held angle (#450), an interrupted orbit and a camera zone's authored angle (#518) have all done this. The rule and its inverse live in [FOLLOWCAM_MATH.H](../SOURCES/FOLLOWCAM_MATH.H). `FollowCamAdoptAngle()` ([EXTFUNC.CPP](../SOURCES/EXTFUNC.CPP)) solves the rule for the current `BetaCam`, so nothing is owed: call it after writing `BetaCam` on any path the Auto camera might run under. `FollowCamForgetManualGesture()` is its companion: it drops an orbit in flight when something else takes the camera.

### Off-screen recenter (original behavior)

When the hero projects outside the screen clip bounds (`MainLoop` in [PERSO.CPP](../SOURCES/PERSO.CPP)), less a margin of 80, 100, 80 and 50 pixels on the left, right, top and bottom:

- **Exterior:** `StartXCube`/`StartZCube` snap to the hero's rotated position, then `CameraCenter(0)` applies it without reorienting `BetaCam`. The margins are 1997 pixels; under the exterior view lock they follow the focal (`ExtFov_Margin`), so the snap fires at the original distance from the edge at any height.
- **Interior:** the half-step follow above.

### Manual controls

- **Enter (`I_RETURN`):** `CameraCenter(1)`, a full reorient behind the hero (`MainLoop` in [PERSO.CPP](../SOURCES/PERSO.CPP)). With the Auto camera on it goes through `FollowCamCenterView(TRUE)`, which calls `FollowCamResetToView` as well. The mouse's middle button (`GereExtKeys`) is `FollowCamCenterView(FALSE)`: it leaves the zoom, and asks again on every step it is down. Both are cuts unless `cam_center_blend_ms` is on ([below](#blending-into-and-out-of-a-shot)). Inside a shot's box both can [release the shot](#releasing-a-shot).
- **Camera cycle (`I_CAMERA`):** rotates `AddBetaCam` by 1024. Classic: `CameraCenter(2)` (preset `AlphaCam` / `VueDistance`). Auto camera: recomputes `VueOffset*` / `BetaCam` from the hero and `AddBetaCam`, then `CameraCenter(3)`, so zoom and tilt are kept.
- **`GereExtKeys`:** keyboard tilt, zoom and pan ([SOURCES/EXTFUNC.CPP](../SOURCES/EXTFUNC.CPP)).

## CameraCenter ([SOURCES/INTEXT.CPP](../SOURCES/INTEXT.CPP))

The central recentring function. `flagbeta` controls the angle:

| flagbeta | Effect                                                                                                        |
| -------- | ------------------------------------------------------------------------------------------------------------- |
| 0        | Apply `Start*Cube` to `VueOffset*`; **no** angle change                                                       |
| 1        | Reorient behind hero (`BetaCam = 2048 - heroBeta`); reset `AddBetaCam`, `AlphaCam`, `VueDistance` to defaults |
| 2        | Like 1 but preserves `AddBetaCam` (oriented camera cycle)                                                     |
| 3        | No globals modified; just calls `SetFollowCamera` / `SetPosCamera`. Skips `SearchCameraPos`                   |

Then, in an interior, `SetPosCamera` on the tile-grid position. In an exterior, `SetFollowCamera`, then (if `flagbeta != 3` and no `CameraZone`) `SearchCameraPos`; on a hit it overrides with `SetPosCamera` + `SetTargetCamera` and sets `FlagCameraForcee`.

### SearchCameraPos ([SOURCES/3DEXT/MAPTOOLS.CPP](../SOURCES/3DEXT/MAPTOOLS.CPP))

Probes terrain and decors along the camera-to-target line for an unoccluded position, from 1000 out to `VueDistance` in 512-unit steps, checking `CalculAltitudeObjet` and the `NbObjDecors` bounding boxes. Cost is proportional to `(VueDistance - 1000) / 512 * NbObjDecors`.

## Camera zones (authored shots)

A zone of type 1 re-aims the camera when the hero is inside its box. `SetZoneCamera` ([OBJECT.CPP](../SOURCES/OBJECT.CPP)) applies `Info0`–`Info2` as the render anchor (`Start*Cube`) and, outdoors, `Info3`–`Info6` as `AlphaCam` / `BetaCam` / `GammaCam` / `VueDistance`, then raises `CameraZone` and `FlagCameraForcee`. The zone fields and the `Info7` flag word are in [ZONES.md](ZONES.md).

### Two shapes, decided by Info7

The dispatch fires when the hero is `NumObjFollow` and `ZONE_ON` is set, and then only if one of:

| condition | effect |
| --- | --- |
| `ZONE_OBLIGATOIRE` | fires **every frame** the hero is inside: the shot holds the view while he stays (a *forced* or holding zone) |
| `CubeMode == CUBE_INTERIEUR` | same, every frame: this is how interior cameras work at all |
| `!ZONE_ACTIVE AND AllCameras` | fires **once**, then latches `ZONE_ACTIVE` (a *latching* zone) |

`ZONE_ACTIVE` is cleared when the hero leaves the box, so re-entering re-arms the zone; a Life script can also clear it ([GERELIFE.CPP](../SOURCES/GERELIFE.CPP)). Of the 247 exterior camera zones enabled in the GOG data, 133 latch and the rest are forced. The US disc has cube 42's zones 17 and 18 switched off and lacks cube 107's zone 17, so check a zone named by cube and index against the data being played. `zonelist` prints `Info7` with its bits named.

### What a camera zone also switches off

`CameraZone` gates three behaviours besides the angle, and anything that suppresses or bypasses zones inherits all of them:

- **The hidden-hero recovery.** When the hero is fully masked, the engine recentres, unless `CameraZone` is set ([OBJECT.CPP](../SOURCES/OBJECT.CPP)): an authored shot is assumed deliberate.
- **The follow update, for that frame.** `UpdateFollowCameraExt` runs inside `if (!CameraZone)` ([PERSO.CPP](../SOURCES/PERSO.CPP)), so on the frame a zone claims the view its writes reach the screen untouched.
- **The camera's controls.** `I_RETURN` does nothing inside a zone, and `GereExtKeys`, which reads the tilt and zoom keys, the mouse and the right stick, is not called. With `cam_zone_release` on, Center camera is let through ([below](#releasing-a-shot)).

`FlagCameraForcee` outlives the zone: the off-screen path clears it and restores `AlphaCam` / `GammaCam` / `VueDistance` to the `VueCamera` presets, which is how the classic camera gives a forced shot's parameters back.

### Interaction with the Auto camera

A zone writes `BetaCam` directly, so it calls `FollowCamAdoptAngle` to keep its angle. Six settings decide what a shot does to the Auto camera, each described below: `cam_zone_skip` (a latching shot is passed over while the player steers), `cam_zone_return` (the angle and pitch are given back on leaving the box), `cam_zone_height` (a lent shot's eye is kept off the ground), `cam_zone_release` (Center camera takes the view back from a shot), `cam_shot_blend_ms` (taking the view and giving it back are blends) and `cam_scene_carry` (under [Scene changes](#scene-changes)).

With those off, what survives a shot is `cam_hold_angle`'s decision: on, the shot's angle is held until the player orbits or a recentre; off, the pan drift hands it back as the hero walks. What is held is the offset, not the shot: the zone's world yaw becomes a pan from the hero's facing on the frame it fired, so his first turn loses the authored direction. The pitch stays as authored, because the exterior Auto camera skips the path that restores the presets.

### A shot as a loan

`cam_zone_return` (cfg `FollowCamZoneReturn`, on by default) treats a shot as something the Auto camera lends the view to and gets back:

- When the hero leaves the box of the shot that fired, the yaw pan and the pitch ease back to what the Auto camera had before the shot, at the pan drift's pace (`cam_recenter_drift`), whether or not he walks. The return starts from the angle on screen, so leaving a forced zone is one motion.
- An axis the player sets by hand while the shot has the camera is theirs and is not given back: an orbit or the quarter-turn key for the yaw, a tilt for the pitch.
- A second shot firing before the first is returned changes what is on screen, not what is owed.
- The loan ends without a return when something else decides where the camera points: Center camera and every `CameraCenter(1)` or `(2)` (the hidden-hero recovery and a script's camera order included), a cutscene, the Auto camera switched off, a load.
- Straight out of a cutscene, a shot that fires as control returns owes back "behind the hero" for the yaw (`FollowCamNoteCinema()`); the ferry's arrival on the Desert Island is one.
- A visit to an interior does not end it: a door's `CameraCenter(0)` leaves pan and pitch alone. What was owed going in is owed coming out, except that the yaw becomes "behind the hero", since the hero comes out facing the other way and the old pan would put the camera beside or in front of him. Most interior-to-exterior doors land inside a camera zone, so this is the common case.
- What is owed for the pitch is the Auto camera's own pitch, `FollowCamOwnAlpha`, not `AlphaCam` as it stands: a zone and `CameraCenter`'s obstruction search both leave a pitch in `AlphaCam` that is neither the player's nor the camera's rest. `FollowCamOwnAlpha` is written in three places only: the player tilting, a recentre setting its preset before the search runs, and a load.
- A save holds `AlphaCam` and not whose it was, so a load asks (`FollowCamNoteLoadedPitch()`). It is a shot's if an active camera zone has the same pitch, and the search's if the search, run again on the loaded view from the preset, answers the same to within 20 units; the Steam Classic's saves are up to 16 off. Either way, or past what the player can tilt to, the Auto camera's own pitch is the preset. Anything else is the player's tilt and is kept.
- `AlphaCam` is set to that pitch at the first update after a load, and at the first one after the classic camera had the view (`FollowCamTakesOver`), with the clearance for the place settled as after a door.

`cam_zone_anchor` (cfg `FollowCamZoneAnchor`, prototype, off) holds a latching zone's world yaw while the hero is inside its box, by re-solving the pan against his facing every frame, as forced zones already behave. It ends at the box edge and gives nothing back.

Knowing the hero is inside a latching zone's box needs more than `CameraZone`, which is true only on the frame the shot is applied. `CheckZoneSce` sets `FollowCamInShotBox` on each frame the followed object stands in the box of a camera zone that has fired; `camtrace` reports it as `inshot`, beside `loan` (1 yaw, 2 pitch, 4 on its way back).

### Keeping a lent shot's eye off the ground

A lent shot gives the Auto camera its yaw and pitch, not its look-at point or its distance: the Auto camera swings its own boom (13,750 about the hero's feet, the look-at leading him by `DISTANCE_VISEE`) at the shot's pitch. Two things then put the eye at or under the ground, where the terrain near the camera is not drawn:

- **A flat shot authored about a raised point.** The demo's Desert Island beach (cube 203) is 2.4 degrees about a point 1,100 over the sand; lent, the eye sits about 740 over the ground and the bottom of the frame shows the missing terrain. Of the 133 latching exterior shots in the game data, the median aims 768 over its box's floor.
- **A hill behind the hero.** The lent yaw turns with him, so a turn on the spot swings the boom round, and `cam_ground` leaves a shot's box alone. Turning left under cube 75's shot (Emerald Moon) takes the eye 1,100 under the hill.

`cam_zone_height` (cfg `FollowCamZoneHeight`, on by default) answers each in the frame only, in `FollowCamHeightStep()` from `FollowCamSetView()`:

- **The lift.** While the hero is in the box of the shot that fired and the pitch is still the shot's, the look-at point rises until the eye is `FOLLOW_CAM_ZONE_HEIGHT_FLOOR` (1,500) over the ground under the hero, never higher than the shot itself aimed over the ground under its look-at point (`FollowCamNoteShotAim()`, from `SetZoneCamera`; capped at 4,096, 0 when the look-at point is outside the scene). The lift is what the eye needs, not what the shot aimed: the demo's scene 209 aims at the harbour 5,800 beyond its box, and lifting by the shot's aim turned the view to the sky over a flying car. The ground is read under the hero, not under the look-at point, which leads him onto a rock face in scene 216.
- **The floor pitch.** While anything of a shot is lent (the return included), the pitch rises as far as it takes to keep the eye 1,500 over the ground under it and the line from the eye to the look-at point `cam_ground_clear` over the ground at four points along it.

Both ease in and out with a 130 ms time constant (`FOLLOW_CAM_ZONE_HEIGHT_EASE_MS`) and snap across a cut. The view can be set more than once at one reading of the clock, and only the last one is drawn: a script's `CAM_FOLLOW` sets one about the followed object's tile in the middle of a step, and the Auto camera's update replaces it. Each works from where the reading before left the two, so a view that is never drawn adds nothing to the frame. The globals are untouched, so the camera's own state, `camtrace`'s `vx vy vz alpha beta dist`, is the same with the setting on or off; `sy` and `salpha` carry the change. Off, the frame is that of the build before the setting, on every row of the demo reel and the Moon route. In the demo it changes scenes 203, 208, 211 and 212; `test_camzone_height.sh` checks the beach, the Moon turn, the harbour left alone, as Twinsen gets off the car there too, and the off path.

### Where the ground leaves a shot's box

A zone's box is as high as its author drew it, and outdoors the ground under it slopes. In places the ground dips under a holding zone's floor or rises over its top, and a hero who walks on is out of the box for a moment and then in the next one. On the trail from the graveyard to the School of Magic (cube 61) that happens twice, between the boxes of zones 14 and 15 and of 15 and 18: seen from above the boxes touch, but the trail runs 10 to 255 under zone 15's floor there, for up to a second of walking. The classic camera shows nothing of it, since nothing re-aims the view in between.

So the Auto camera leaves the view on the shot there. `CheckZoneSce` tells it two things about the followed object: that a holding zone has the view with it in the box (`FollowCamNoteHeldShot()`), and, on a frame it is in no camera zone's box, that it is under or over the box of an enabled holding zone by no more than `FOLLOW_CAM_SHOT_REACH` (384; `FollowCamNearShotBox`, from `ZonePointUnderOrOverBox()`). While the second holds and it is no further than `FOLLOW_CAM_SHOT_GAP` (1,536) along the ground from where it was last in a box, `UpdateFollowCameraExt` returns before it reads or counts anything, so the frame is one more frame of the shot. `camtrace` shows it as `zone 0` with `auto 0`.

- **Only up and down.** Out of the side of a box the view is handed back on that frame. Of 65 pairs of holding zones a hero can walk between in the retail outdoor scenes, 49 touch, and past cube 61's the narrowest gap seen from above is over 1,500 wide: no width on the ground separates a gap from an exit.
- **It keeps, it does not fire.** The next zone's shot starts in its own box. In cube 132 the ground within reach under zone 5's floor is some 6,000 units across, and a hero who comes there from elsewhere has the Auto camera's view, as anywhere else.
- **Anything that asks for the view ends it, until a zone holds it again:** the player's orbit, tilt, pan keys and quarter turn (`FollowCamPlayerTook()`), a zoom (`FollowCamBaseDist` is not what it was in the box), every cut (`FollowCamBlendCut()`), a sign's shot, a hero drawn hidden. The update then runs on that frame and blends out of the shot, as it does on leaving a box.
- **No setting.** The view there is what the classic camera shows, and the hand-back itself is unchanged.

`test_camzone_under.sh` compares the two cameras on that trail, frame by frame.

### Passing a latching shot over

`cam_zone_skip` (cfg `FollowCamZoneSkip`, on by default): the dispatch in `CheckZoneSce` passes a latching zone over while the Auto camera is on, the hero's `Move` is `MOVE_MANUAL` and no cutscene runs. Forced zones, interiors, the classic camera and a hero a script is moving are as before. A zone passed over is not latched, so it fires if a script takes the hero over inside the box, and it still shadows the camera zones after it in the list.

Everything `CameraZone` gates stays on, so a shot authored for a spot where the hero is hidden no longer covers it and the hidden-hero recovery fires there instead. A door that lands in a latching zone becomes an arrival with no shot; `cam_scene_carry` makes that arrival clean.

### Releasing a shot

`cam_zone_release` (cfg `FollowCamZoneRelease`, experimental, off by default): Center camera, asked for in the box of a shot that has fired, gives the view back to the Auto camera behind the hero, and the shot stays released until he leaves its box (ground that dips just under it, within `FOLLOW_CAM_SHOT_REACH`, is still inside). `FollowCamCenterView()` does it, from Enter or the pad's B, and from the middle button, which `MainLoop` reads itself while a shot holds the view.

- **What says so is a flag of the zone's.** Every camera zone with `ZONE_ACTIVE` gets `ZONE_RELEASED` in `Info7`, and `CheckZoneSce` asks `FollowCamShotReleased()` before it applies one. The flag counts only beside `ZONE_ACTIVE`, so whatever arms a zone again ends the release: leaving the box, a Life script, a scene change. `Info7` is in the savegame, so a save made in a released shot loads with the view it was made with, and a recording, which starts from a save, replays the same. An executable without the setting ignores the flag.
- **A released zone still shadows** the camera zones after it in the list, as one passed over does. A zone beside it that the hero walks into is another shot, and takes the view.
- **The view is the Auto camera's in every way.** `CameraZone` and `FollowCamInShotBox` are clear, so the orbit, the zoom, the hidden-hero recovery and `cam_obstruct` act as they do outside. Nothing of the loan is owed: Center camera ends it.
- **It is a blend**, over `cam_center_blend_ms`, or over `cam_shot_blend_ms` while that is 0, so a shot that glides in glides out. The shot stays on screen for `FOLLOW_CAM_RELEASE_HOLD_MS` first (`FollowCamBlendHold`), so what it shows is not taken away at once. One let go while it is still on its way in is not held, and a second press goes to him without the wait.
- **The button has to go down in the box.** Held from outside it does not release the shot he walks into.
- **What the mouse did under the shot is dropped.** Nothing reads its motion while a shot holds the view, so it adds up, and in free orbit (`cam_mouse_drag 0`) it would turn the camera away on the first update.
- **In a cutscene, and with the Auto camera or the setting off,** a released shot is applied again and is released no longer.

### Blending into and out of a shot

`cam_shot_blend_ms` (cfg `FollowCamShotBlendMs`, default 900, 0 for the cut) blends the frame from the view on screen to the new one over that many milliseconds, eased in and out. Both ends are named moments, not guessed from the size of a jump: the zone about to write its shot (`FollowCamShotTookView()`, from `SetZoneCamera`), and the first Auto camera update after one. Each parameter (look-at point, distance, yaw, pitch, roll) blends on its own, the angles the short way round (the pitch too: a shot from below writes it as just under a whole turn), toward the view as it is on each frame, since the Auto camera's own view keeps moving. The yaw keeps to the side it took (`FollowCamBlendTurn`): half a turn from the start the short way round changes sides, and a view part of the way there would jump.

Center camera is a third named moment, with a length of its own: `cam_center_blend_ms` (cfg `FollowCamCenterBlendMs`, default 0, the cut). `FollowCamCenterView()` makes the same cut and keeps the view on screen for the blend to start from. The blend starts on the next Auto camera update, not on the press: the key is read between two simulation steps, on the frame's clock, which may be ahead of the step's, and a blend started on it would be over before it began.

The blend is in the frame only. `FollowCamSetView()` sets the exterior camera for `CameraCenter` and the scene render from the globals, or from the blend while one runs; the globals are what they would be without it. The scene is drawn whole on each frame of a blend.

Code that borrows the 3D camera mid-frame (a 3D icon such as the holomap globe, the inventory, the behaviour menu) puts it back with `Init3DExtView`, which applies the view the last scene render showed (`FollowCamApplyShownView()`), not the globals. Above 60 fps a frame with no simulation step does not redraw the terrain, so the actors drawn on it must use the camera the terrain was drawn with; the globals hold the shot's end view during a blend and leave out `cam_obstruct`'s extra pitch.

`gfx_interp` ([GFX_OPTIONS.md](GFX_OPTIONS.md)) draws the frames between two simulation steps with a view between the last two steps' (`FollowCamBetweenStep()`, `FollowCamBetweenPlace()`), and the interior follow's pan where the hero is drawn. That view is in place only while the scene is drawn, between `FollowCamSceneBegin()` and `FollowCamSceneEnd()`; everything outside sees the camera as it is with the setting off. The view is drawn between two steps when the Auto camera's update ran on both or a blend is on, and not across a cut, a step longer than 1000 units or 45 degrees, or a step the followed object was put somewhere in.

- **The pitch rises over what would hide the hero on the way.** With `cam_obstruct` on, `FollowCamBlendRiseStep()` works out, at the start of a blend and again on each step of it, how much steeper the views still ahead have to be to show him, and the frame adds that as a rise: nothing at either end, all of it in the middle (`FollowCamBlendRiseAt`). It only grows, so the view goes up once and comes down once. It asks the ground first, which it knows exactly, so a blend with a clear way is drawn as it is without the setting; the scenery's boxes are larger than what is drawn and are asked only once he has been drawn hidden. A place where one of the two shots themselves hides him is left to the shot.
- **Nothing else answers a hero hidden mid-blend.** The hidden-hero recovery and the rest of `cam_obstruct` wait for the blend to end.
- **It never runs across a cut.** A blend starts only from a view the Auto camera showed of the same scene with nothing else having had the view since, and ends at once at Center camera (unless `cam_center_blend_ms` is on), every other `CameraCenter(1)` or `(2)`, the quarter-turn key, a scene change other than the next bullet's, a building, a cutscene, a load or the Auto camera switched off. A shot over a door that fires on arrival is therefore a cut; walking out of it blends.
- **A seam walked over is not a cut.** Between two outdoor scenes nothing fades and the next one shows the same ground, so `FollowCamWalkIntoScene()`, from `ChangeCube`, takes the view on screen into the next scene: moved by the 32768 units between the two scenes' corners on the island's map, not by how far the hero's position jumped, which has his step over the edge in it. A shot waiting on the first step there, or one given back on it, blends from that view, and a blend already running goes on. With the horizon off the seam fades, and is a cut.
- **A sign's shot is shown at once with `cam_text_glide 0`,** and under a message the glide below leaves out. A sign that names a camera zone (`GereZoneMessage`) applies the shot, draws one frame and holds it still under the message. A blend in would freeze its first instant, so that shot is applied whole (`FollowCamShotAtOnce()`); closing the message blends back out.
- **The way back from a sign can have a length of its own.** `cam_sign_blend_ms` (cfg `FollowCamSignBlendMs`, default 0, which is `cam_shot_blend_ms`) is for the blend back from the shot a sign showed, to the Auto camera or to the shot of a held zone the hero stands in. The zone cannot say who opened the shot: a sign names an ordinary camera zone, and those of cubes 57, 97 and 98 are on and hold the view of whoever walks into their box as well. So it is the moment that says it. `FollowCamShotAtOnce()` notes the step a sign was read on, and a blend that starts by the update of the next step takes the sign's length (`FollowCamShotMs`). A shot a script switches on (`LM_SET_CAMERA`) is a zone's, whoever speaks under it. Only the look-at point, the distance and the start of the turn keep to it: with `cam_zone_return` the yaw and the pitch come back at the drift's pace, about 1.7 s for a quarter turn, under any blend.
- **A glide can go on behind a text.** With `cam_text_glide` (cfg `FollowCamTextGlide`, on by default) a sign's shot keeps its blend in (`FollowCamSignGlides()`), and so does any blend that runs when `Dial()` opens. While it runs, `DialGlideFrame()` in [MESSAGE.CPP](../SOURCES/MESSAGE.CPP) draws the whole scene each frame, takes a new copy of it for when the message closes, and puts the window, the page's letters and the arrow back over it. From the blend's end on, only the bodies are drawn again, as in any message. Closing a message sets the game clock back, so a blend that still runs is moved with it (`FollowCamBlendGoOnFrom()`). Full-screen messages, a voice with the text off and a question's choices are left out: a sign's shot is shown at once there, and another blend waits.
- **Center camera, held or pressed again.** The middle button asks on every step it is down, which is one blend that goes on, not one started over on each step. A second press during the blend starts a new one from the view on screen. A shot that takes the view during it, or a press while a shot is being left, blends on from the view on screen as well. Center camera does nothing while a shot holds the view, unless it [releases it](#releasing-a-shot).
- **From one shot straight into another**, the blend runs between the two shots' views. Between zones 31 and 32 in cube 90 (US disc) that is a 175-degree swing past the houses, with the hero hidden for a few frames before the rise reaches them; the recentre leaves it alone until the blend ends.
- **A shot that fires once** (under `cam_zone_skip 0`, or for a scripted hero) has one frame, so the blend runs from the view before it toward the Auto camera's, which has adopted the shot's yaw.
- A console `teleport` within a scene is not a cut.

## Auto camera (`FollowCamera`)

Config key `FollowCamera` (0 = classic, 1 = auto; default 0, legacy key `AutoCameraCenter` also read), toggled in Options → Advanced options → Camera. When on, outdoors and outside camera zones and cutscenes, it is a third-person follow. Tuning constants are in `FOLLOWCAM_CFG.H`, logic in [SOURCES/FOLLOWCAM.CPP](../SOURCES/FOLLOWCAM.CPP) and `EXTFUNC.CPP`.

### Spring arm (zoom)

- **`FollowCamBaseDist`:** the target distance (numpad `/` closer, `*` farther, mouse wheel; clamped `FOLLOW_CAM_DIST_MIN`–`FOLLOW_CAM_DIST_MAX`).
- **`FollowCamEffectiveDist`:** the smoothed length, private to `FOLLOWCAM.CPP`, moving toward `FollowCamBaseDist` by `FOLLOW_CAM_SPRING_RECOVER` per frame either way.
- **`VueDistance`** is set from `FollowCamEffectiveDist` before `CameraCenter(3)`, so the terrain render matches the eased distance.

The zoom is per session: `FollowCamBaseDist` is neither persisted nor a cvar. Only the first-frame init and Center camera write the resting value (`FOLLOW_CAM_INITIAL_DIST`, the midpoint of the two `DefVueDistance` presets).

### Distance by pitch

`cam_pitch_zoom` (cfg `FollowCamPitchZoom`, experimental, off by default) makes the arm's length a function of the pitch, `FollowCamPitchZoomDist()`: the player's zoom at `FOLLOW_CAM_PITCH_ZOOM_FULL` (300, the lower preset) and above, shorter as the camera is tilted down from there, shortest at `FOLLOW_CAM_ALPHA_MIN`. From the resting zoom of 13,750 that is 12,383 at a pitch of 235 and 10,350 at 150, eased at both ends. The arm heads for `FollowCamWantedDist()` instead of `FollowCamBaseDist`, with a time constant of `FOLLOW_CAM_PITCH_ZOOM_EASE_MS`, and nothing else reads the function. The pitch and the zoom alone decide the distance, so the same tilt ends at the same distance whichever device made it and at any frame rate.

- **The player's zoom** is the longest the arm gets, and it is never written. A longer zoom is a longer arm at every pitch. A zoom at or under `FOLLOW_CAM_PITCH_ZOOM_NEAREST` (9,500) is left as it is: the coupling does not come closer than that by itself, because at the lowest pitch an arm much shorter has the eye so low that the ground near it is not drawn.
- **`cam_obstruct`, `cam_ground` and `cam_zone_height`** change the pitch or the height of the frame, not `AlphaCam`, and do not count: a view raised over a wall keeps the arm of the tilt the player set. An arm that went out as the view climbs would move the eye behind the next wall.
- **A scripted shot** that holds the view has its own distance. One that lends its pitch leaves the arm at the pitch it owes back, inside its box and on the way out, so the arm does not run in and out with a loan.
- **Center camera** and the other cuts have the arm at the length for their pitch from the first frame. A recentre's pitch is a preset, so that is the player's full zoom.
- **What it follows** does not matter: a car gets the same arm. Interiors have no distance and the classic camera no arm, so neither changes.

### Lazy orbit and pan

- **Rotation lag:** `BetaCam` eases toward behind the hero, paced by `cam_ease_ms` (see [Eases paced by the clock](#eases-paced-by-the-clock)).
- **Pan:** `[` / `]` adjust `AddBetaCam`. With `cam_hold_angle` on (default off) the pan is held until Center camera or an ordered scene change, both through `CameraCenter(1)`. With `cam_hold_angle 0` it comes back toward centre while the hero walks (by distance walked with the world anchor, below), and is kept while he stands.

### World anchor (prototype)

`cam_world_anchor` (cfg `FollowCamWorldAnchor`, on by default, with `cam_hold_angle 0`) changes what the horizontal angle is held against. Off, the camera aims behind the hero offset by `AddBetaCam`, so his turns turn the camera. On, each update takes the hero's turn since the previous update back out of `AddBetaCam`, leaving the target fixed in the world. Whatever else wrote the offset (an orbit, `[` / `]`, the quarter-turn key, a script) is kept.

While `ManualCameraOrbitActive` is up the turn is taken out with the setting off as well. An orbit's lerp is tight on the target, so his turn, some 30 units a step against the 18 of a full stick at the default sensitivity, would otherwise carry the camera his way against the stick (#731). The offset the player lets go at is what the follow resumes from: held with `cam_hold_angle 1`, drifting home after `cam_recenter_delay` without it.

| | `cam_hold_angle 0` | `cam_hold_angle 1` |
|---|---|---|
| anchor off | back behind him on the clock, following every turn | the offset kept, turning with him |
| anchor on | back behind him by the ground he walks | a free camera that only the player turns |

With the anchor on and `cam_hold_angle 0`, the pan drift is replaced by a pull paced by distance: each update the pan closes on behind him by the ground covered since the last one. `cam_world_return` (cfg `FollowCamWorldReturn`, 700, 0 for none) is that distance in world units, about 95% of the way round after two and a half of them. Turning on the spot, standing and walking backwards do not pull; sliding along a wall does. The pull waits out the grace after the player moved the camera, and stands down while a shot's yaw is owed and across a teleport or a scene seam.

`cam_world_leash` (cfg `FollowCamWorldLeash`, 0, up to 500) puts the camera on a leash in place of that pull. `FollowCamLeashStep()` in [FOLLOWCAM_MATH.H](../SOURCES/FOLLOWCAM_MATH.H) turns the pan toward the direction he moves in by the sideways part of his motion over the leash's length, which is `FollowCamEffectiveDist` at 100 and a third of it at 300. The two differ in where they aim and how fast they go: the pull closes a share of whatever is left toward his back, so it is fastest when he runs straight at the camera; the leash turns the view by what crosses it, so it is fastest when he runs across and does nothing when he runs along it. Only one of them runs, and the leash keeps the pull's rules: the grace after an orbit, a shot's loan, no turn from backing up, and none across a teleport or a seam. After an orbit it starts from the angle the player left.

| After a quarter turn of his, at a run (2840 units a second), at the resting arm | fastest turn, degrees a second | halfway round | within ten degrees |
|---|---|---|---|
| `cam_world_leash 0`, the pull | 160 | 0.5 s | 1.0 s |
| 100 | 13 | 4.3 s | 11.8 s |
| 300 | 35 | 1.8 s | 3.9 s |
| 500 | 56 | 1.3 s | 2.7 s |

The turn is taken out only across consecutive updates: after a frame without one (a holding shot, a cutscene, a building) or a cut, the offset is taken as it stands. `FollowCamAdoptAngle` tells the anchor the turn so far is already in the offset. With `cam_zone_return` on, what a shot owes for the yaw is a world direction too, so leaving the box restores where the camera faced before the shot. Inside a latching shot's box the anchor holds the shot's angle, as `cam_zone_anchor` does.

### Orbit gestures (mouse drag, right stick)

Every analog source goes through `ApplyManualCameraNudge` ([EXTFUNC.CPP](../SOURCES/EXTFUNC.CPP)), which clamps each axis identically. A horizontal orbit has three parts:

- **Start.** The first frame of a gesture calls `FollowCamAdoptAngle`, so the delta applies from the angle on screen. Only the first frame: every frame would halve the stick's travel.
- **Drive.** Orbiting uses a tight lerp divisor (`cam_smooth`, default 2) and re-arms `FollowCamReengageDelay` each frame.
- **Release, the stick.** The last speed decays by `cam_glide` percent per frame and is fed back through the same nudge, so the orbit does not stop dead and `AddBetaCam` moves with it. It suits a stick, which springs back to centre: no input means the player let go.
- **Release, the mouse.** No motion only says that the pointer is still, so there is no follow-through. The lerp trails the pointer by about one step of its motion, so the orbit stays active until `BetaCam` is on its target (`FollowCamOrbitLag`), a few steps, and the camera has then turned by exactly what the pointer asked for.

`FollowCamForgetManualGesture()` ends a gesture outright, from the per-frame check for camera zone, cutscene, interior or camera-off, and from `CameraCenter`.

The orbit lerp, the glide decay and the pan drift are a share per call of `UpdateFollowCameraExt`, which runs inside the fixed simulation step ([MOVEMENT_FRAMERATE.md](MOVEMENT_FRAMERATE.md); `FixedTimestep`, 16 ms by default), not once per rendered frame. With the step on they take the same time at any frame rate; with `fixedtimestep off` they run once per frame.

### Eases paced by the clock

Two settings pace an ease by the game clock (`TimerRefHR`, which stands still in a menu and is what a replay reproduces), using the time since the previous update (`FollowCamEaseTick()`):

- **`cam_ease_ms`** (cfg `FollowCamEaseMs`, default 300): the time constant of the turn behind the hero. 300 is the 2022 Classic release's pace (a quarter turn within 5% in about 0.9 s); 600 is within a tenth of the per-update lerp's at the default step; 0 goes back to that lerp. Unlike the lerp, which stops inside a 10 unit snap threshold, the timed ease lands on its target. A player-driven orbit keeps `cam_smooth`.
- **`cam_target_ms`** (cfg `FollowCamTargetMs`, default 300): the camera looks at a spot `DISTANCE_VISEE` ahead of the hero; the look-at point trails that spot and closes on it with this time constant (`FollowCamEaseLookAt()`). The three axes close as one distance (`FollowCamEaseVectorMs()`), so the view goes straight to the spot and lands on every axis at once. 0 pins it.

The step is `FollowCamEaseStepMs()` in [FOLLOWCAM_MATH.H](../SOURCES/FOLLOWCAM_MATH.H), in two parts (`FollowCamEaseLength()`):

- **Far off, a share** of `2dt / (2tau + dt)` of what is left, which follows `1 - exp(-dt / tau)` within one percent while an update is under a third of the time constant and cannot overshoot until an update is twice it.
- **At the end, a brake.** Once the share has come down to the ease's braking speed (`FOLLOW_CAM_ROT_BRAKE_RATE` and its like in `FOLLOWCAM_CFG.H`), it slows at an even rate and stops on the target two time constants later. The speed there is `sqrt(brake * left / tau)`, equal to the share's where the two meet. The length of such a move is exact for any update, so this part takes the same time at any frame rate too. A unit a second is the least it moves, only so that rounding cannot leave it short.

A higher braking speed brings the camera home sooner, and from farther out. At 300 ms the yaw brakes over its last 120 units (10 degrees), at 600 over 240. The move is worked in thousandths of a unit, with the remainder carried to the next update.

The world anchor's return (`FollowCamWorldReturnStep()`) and `cam_zone_height` (`FollowCamHeightStep()`) use the same step, the first with the ground walked in place of the time.

Three rules keep time that was not a frame from turning into a jump:

- **A step without the update restarts the clock.** `FollowCamNoteFrame()` counts simulation steps; an update that does not follow one on the previous step moves nothing. A camera zone, a cutscene or a building may have held the view for any length of time.
- **A cut restarts it too:** `FollowCamSyncTarget()` and `FollowCamForgetLoan()`, which cover Center camera, every `CameraCenter(1)` and `(2)`, the quarter-turn key, an arrival under `cam_scene_carry` and a load. The look-at point goes back onto its spot at the same moments.
- **A long update is paced as 100 ms** (`FOLLOW_CAM_EASE_DT_MAX`).

What `cam_target_ms` keeps is how far the look-at point trails, not where it is: walking across a scene seam renumbers the world without moving the hero on screen. A spot that moved more than `FOLLOW_CAM_TARGET_JUMP` in one update was not walked there, and the trail is held for that update.

### Apply path

The Auto camera applies its view with `CameraCenter(3)`: current globals only, without the classic `SearchCameraPos` snap. The view is kept clear of terrain by `cam_ground` and of scenery by `cam_obstruct`, both below.

- **Tilt:** the Camera-level inputs (`I_CAMERA_LEVEL_PLUS` / `I_CAMERA_LEVEL_MOINS`, numpad `+` / `-` and Page Up / Page Down by default) move `AlphaCam` freely in 150–600 instead of switching between the two `VueCamera` presets, every frame while held. Being an input action, it follows rebinding.
- **Zoom and pan** read raw scancodes through `CheckKey` in `GereExtKeys`, so they cannot be rebound.

### Tall render heights

The exterior projection has a fixed focal (`ChampX`/`ChampZ` = 600), so with `gfx_fov` off a taller framebuffer shows more vertical field of view instead of zooming: the frame fills with sky and the hero shrinks ([WIDESCREEN.md](WIDESCREEN.md), "Vertical framing at HD"). The Auto camera keeps its distance and pitch at every height. `gfx_fov 1` (`ExteriorFov`, [GFX_OPTIONS.md](GFX_OPTIONS.md)) scales the focal with the height instead, so the frame shows the 1997 view at any resolution. An HD recompose (`cam_hd`) that pulled the boom in and steepened the pitch at tall heights was retired with it.

### Ground clearance

The exterior does not draw a terrain polygon with a corner less than 3,000 units (`CLIP_NEAR`) in front of the eye, so a hill the camera swings into is a black part of the picture, up to three quarters of it, before and after the moment it hides the hero. `cam_ground` (cfg `FollowCamGround`, on by default) keeps the view out of it. The ground is known everywhere in the section, so nothing has to be waited for: `FollowCamGroundPitch()` works out the lowest pitch that keeps the eye `FOLLOW_CAM_ZONE_HEIGHT_FLOOR` (1,500) over the ground under it and the line from the eye to the look-at point `cam_ground_clear` over the ground at four points along it (`FollowCamHeightPitchFor()`, which a lent shot's floor pitch uses too), at most 64 degrees.

- **It looks ahead.** The pitch takes about ten updates to ease in, and a turn brings the hill round in less. So the same question is asked of the views of the next 600 ms (`FOLLOW_CAM_GROUND_AHEAD_MS`), with the hero walking on as he does and the yaw closing on its target. What is needed later is asked for as much lower as the pitch can still rise by then, 700 units a second (`FOLLOW_CAM_GROUND_RATE`), so the tilt starts early instead of all at once.
- **It is part of `cam_obstruct`'s extra**, below: the larger of the two answers is what the extra eases toward. Two eased side by side would add up. With `cam_obstruct 0` the extra is the ground's alone.
- **In the box of a shot that has fired** it is not asked: that view has `cam_zone_height`.

A cliff higher than the camera, close beside the hero, needs a steeper view than the 64 degrees, and part of it stays undrawn while the camera passes it.

### Obstruction clearance

The classic camera asks `SearchCameraPos` once per recentre how steeply to look down to clear terrain, scenery boxes and scripted objects, writes the answer into `AlphaCam`, and gives it back at its next off-screen recentre. The Auto camera has that recentre switched off, so without help the pitch would stay as though the player had set it.

`cam_obstruct` (cfg `FollowCamObstruct`, on by default) runs the same search on every update and keeps the answer out of `AlphaCam`. `FollowCamNeededPitch()` runs `SearchCameraPos` with the globals it writes saved and restored. What the place needs above the player's pitch is an extra, `FollowCamObstructExtra`, that eases toward it up and down (`FOLLOW_CAM_OBSTRUCT_*`), so there is never a pitch to give back. The ground's need (above) goes into the same extra. It reaches the frame through `FollowCamRenderExtraPitch()`, which `CameraCenter` and the scene render add to `AlphaCam` where they set the exterior camera.

With `cam_see_past` (cfg `FollowCamSeePast`, on by default) the search leaves scenery boxes out (`SearchPastDecors`), and any scenery that covers half of the hero is drawn see-through (`NearScenery_Hides`), however far from the eye it is. The ground and scripted objects still raise the extra. It needs `fix_near_scenery`: without it nothing is drawn see-through and scenery counts in the search again (`FollowCamSeesPast()`).

What stands down while it is on and the Auto camera has the view outdoors:

- **`CameraCenter`'s own search** no longer writes `AlphaCam` or raises `FlagCameraForcee`. After a re-aim (flags 1 and 2) or a `cam_scene_carry` arrival the extra starts settled; after a plain re-apply (flag 0, a scene seam) it eases.
- **The hidden-hero recentre**, which would zero the player's pan. A hero drawn hidden while the extra is still rising makes it hurry (`FollowCamObstructHidden()`), by `cam_obstruct_hurry` (cfg `FollowCamObstructHurryDivisor`: the ease divisor on those frames, 1 a cut, 10 the ordinary ease and the default). If the extra has given all the search asked for and he is still hidden, the search cannot see what is in the way: the extra rises by `FOLLOW_CAM_OBSTRUCT_HIDDEN_STEP` per such frame and is held as a floor until he has walked `FOLLOW_CAM_OBSTRUCT_FLOOR_REACH` away.

That climb is bounded. What the boxes miss is cleared within a few steps or not at all; past that the view only ends up straight above whatever hides him. So:

- After `FOLLOW_CAM_OBSTRUCT_CLIMB_MAX` without a frame that showed him, or at a pitch of `FOLLOW_CAM_OBSTRUCT_CLIMB_PITCH`, the climb has failed at this spot. The extra eases back to 0, and an answer of the search no larger than the one that failed is not taken again until he has walked `FOLLOW_CAM_OBSTRUCT_FLOOR_REACH` on, or is hidden with the camera turned `FOLLOW_CAM_OBSTRUCT_FAILED_TURN` from there.
- If he is then hidden for `FOLLOW_CAM_OBSTRUCT_LOST_MS` in a row, the camera turns round behind him (`FollowCamTurnBehind()`), where the classic recentre would cut to, by the follow's own ease and with the pitch and zoom kept. Once: hidden from there too, he is left until he has been seen. The player's hand on the camera starts the wait again.

**Roofs** are left out of the search. A scenery box over the hero's head hides him from above and not from the side, and the search, which looks down over any box the boom crosses, would lift the view into it (the ferryman's pagoda in cube 97 is one). `FollowCamNeededPitch()` hides the boxes `FollowCamIsRoof()` names for the length of the call. Where he is hidden under one because the player's own tilt is steep, the extra goes below 0, as far as the preset pitch and no lower.

Inside the box of a shot that has fired the search is not asked, as the classic camera never searches inside a zone, but a hidden hero is still answered through the floor. A shot starts as written: the extra and floor are dropped when it is applied (`FollowCamObstructShotFired()`). None of this applies in a cutscene.

Only the pitch is taken from the search: the classic search also moves the target in toward the hero, and this does not shorten the boom. It sees what the search sees, boxes sampled every 512 units, so scenery the boxes miss still hides the hero until the floor rises, or until the camera has turned round behind him.

### Manual-override fade

`cam_ground` tilts the view up on top of the player's own tilt. Any manual nudge arms `FollowCamManualHold` (in `ApplyManualCameraNudge`), which drives an `autoFactor` to 0 and with it the margin the line to the hero keeps over a hill, so a player looking low past one gets as low as the hill lets him. The margin comes back over `FollowCamManualHoldFrames` (`cam_manual_hold`, default 45 frames, bounded to 600 because the fade multiplies the counter by 100). The eye's own height over the ground does not yield: orbiting is how a player turns the camera into a hill.

### Performance

- **Idle skip:** a dirty check on hero `X`, `Y`, `Z`, `Beta`, the base distance and `AlphaCam` skips the camera and terrain work while nothing moves.
- **Full refresh on movement:** `FirstTime = AFF_ALL_FLIP` renders and flips the whole frame, through the `AffScene` preamble (`MemoClipWindow` / `UnsetClipWindow` / `ClearImpactRain`) that prevents black edges. A blend forces it on every frame.

### Scene changes

How the hero reaches an outdoor scene decides what `ChangeCube` ([OBJECT.CPP](../SOURCES/OBJECT.CPP)) does to the camera:

| Arrival | `ChangeCube` calls | What the Auto camera is left with | With `cam_scene_carry` |
| --- | --- | --- | --- |
| Walking across the seam between two outdoor scenes | `CameraCenter(0)`, through `FollowCamWalkIntoScene()` | Pan, pitch and yaw as they were | The same |
| A change ordered by a script or the console (`FlagChgCube` 2 or 0) | `CameraCenter(1)` | The pan zeroed; the pitch at the preset, or at the obstruction search's answer | Between two outdoor scenes, pan and pitch kept and the camera behind the hero at that pan. From an interior, as for a door |
| A door out of an interior | `CameraCenter(0)` | The pan kept and the yaw where the last outdoor scene left it, so the camera starts half a turn from its target and swings round; the pitch rewritten when the search finds the building | The pan sent home and the pitch left alone, the camera behind the hero from the first frame |

`cam_scene_carry` (cfg `FollowCamSceneCarry`, on by default): `FollowCamCarryIntoScene()` ([FOLLOWCAM.CPP](../SOURCES/FOLLOWCAM.CPP)) takes the second and third arrivals in place of `ChangeCube`'s centring, except in a cutscene. The pan holds between outdoor scenes and goes home after an interior, where it was set for a view the hero left at the door. The camera is aimed behind the hero at that pan with the lerp's target on it, and the re-engage countdown and any orbit in flight are dropped. A camera zone where the hero lands decides the view either way.

It does not stop an ordered change into an interior from recentring, and it carries a pitch a camera zone left like any other. Where the spot behind the hero is inside the building he just left, he is drawn hidden on the arrival frame and the hidden-hero recentre fires; `cam_obstruct` is the answer to that.

## Tuning settings

The behaviour switches are listed in [CAMERA.md](CAMERA.md#settings). These tune them; all are console cvars with an `lba2.cfg` key, defined in the settings table in [FOLLOWCAM.CPP](../SOURCES/FOLLOWCAM.CPP) (`FollowCamSettings`).

Changing a default that a release has shipped means a move: the cfg writer persists every row, so a player's `lba2.cfg` holds the old default as if chosen. Add the row to `FollowCamDefaultMoves` with the default the release wrote, and raise `FOLLOW_CAM_DEFAULTS_VERSION`. On the next start, `Settings_MoveDefaults` moves each listed row that the player's own file still holds at that value (not one an install's data layer supplied), and the writer stamps `FollowCamDefaults` so it happens once. A default that never reached a release needs no move.

| Console | cfg key | Default | Tunes |
| --- | --- | --- | --- |
| `cam_recenter_delay` | `FollowCamReengageFrames` | 60 | frames before the camera recentres after a manual pan |
| `cam_recenter_drift` | `FollowCamDriftDivisor` | 24 | pan drift divisor (higher is gentler); also paces `cam_zone_return` |
| `cam_world_return` | `FollowCamWorldReturn` | 700 | `cam_world_anchor` with `cam_hold_angle 0`: units walked that pace the return; every value gives the same curve, over more or less ground |
| `cam_obstruct_hurry` | `FollowCamObstructHurryDivisor` | 10 | `cam_obstruct`: ease divisor while the hero is hidden (1 = cut) |
| `cam_ground_clear` | `FollowCamGroundClearance` | 600 | `cam_ground`: keep the sight line this far above terrain |
| `cam_manual_hold` | `FollowCamManualHoldFrames` | 45 | `cam_ground`: frames that margin takes to come back after a manual nudge |

The mouse and stick settings (`cam_mouse*`, `cam_stick*`, `cam_smooth`, `cam_glide`) are in [CONTROLLER.md](CONTROLLER.md).

## Rules for changing the camera

- **Adopt after writing `BetaCam`.** Any path the Auto camera may run under calls `FollowCamAdoptAngle()` after writing `BetaCam` (see [AddBetaCam](#addbetacam-and-why-the-camera-has-two-owners)).
- **Drop what latches, leave what eases.** At a discontinuity (a scene change, a camera zone, a recentre), state that converges by itself (the look-at point's trail, the spring arm) is left alone: carrying a stale value costs a short glide, zeroing it costs a jump. State that does not converge (`FollowCamTargetBeta`, the re-engage and manual-hold counters, the orbit follow-through) must be reset, or it discharges against a situation it was never measured in.
- **Render-time pitch goes through `FollowCamRenderExtraPitch()`.** `AffGrilleExt` ([EXTFUNC.CPP](../SOURCES/EXTFUNC.CPP)) sets the camera again from the globals before it draws, so a change applied around the update's `CameraCenter(3)` and put back never reaches the frame.
- **A new `cam_` setting says what it was before it.** Its row ends `SETTING_BEFORE(v)` when it switches a behaviour on (`v` switches it off), or `SETTING_BEFORE_NONE` when it only tunes another; `make settings-before-check` refuses a row that says neither. With every new behaviour off, the camera's state matches the build without it frame for frame, and the fixtures check that.
- **Check at 480 and at a tall height, with `gfx_fov` off and on.** Off, a tall frame shows more world around the camera than at 480, so a change measured at only one height is half measured.

## Open work

- **Widening the manual `AlphaCam` / `FollowCamBaseDist` clamps with `k` for fine control at tall heights.
- **Scenery occlusion and clipping:** #363.
- **Rebinding zoom and pan**, which read raw scancodes.
- **A faster terrain path**, to cut the CPU cost of the per-frame `RefreshGrille`.

## Code reference

| Concept                 | File                       | Symbol                                                                              |
| ----------------------- | -------------------------- | ----------------------------------------------------------------------------------- |
| Low-level camera        | LIB386/3D/CAMERA.CPP       | `SetCamera`, `SetFollowCamera`, `SetPosCamera`, `SetTargetCamera`, `SetAngleCamera` |
| Camera globals          | LIB386/H/3D/CAMERA.H       | `CameraX`/`Y`/`Z`, `CameraAlpha`/`Beta`/`Gamma`, `Xp`, `Yp`                         |
| View globals            | SOURCES/3DEXT/VAR_EXT.CPP  | `AlphaCam`, `BetaCam`, `GammaCam`, `VueDistance`, `VueOffsetX`/`Y`/`Z`              |
| CameraCenter            | SOURCES/INTEXT.CPP         | `CameraCenter(flagbeta)`                                                            |
| SearchCameraPos         | SOURCES/3DEXT/MAPTOOLS.CPP | `SearchCameraPos(x, y, z, objbeta, mode)`                                           |
| Exterior init           | SOURCES/EXTFUNC.CPP        | `Init3DExtView`, `Init3DExtGame`                                                    |
| Camera level keys       | SOURCES/EXTFUNC.CPP        | `GereExtKeys`: preset switch (classic) or free `AlphaCam` tilt (Auto camera) |
| Main loop follow cam    | SOURCES/PERSO.CPP          | Off-screen check, Enter key recentre; calls into the Auto camera below               |
| Auto camera update      | SOURCES/FOLLOWCAM.CPP      | `UpdateFollowCameraExt`, `FollowCamResetToView`, `FollowCamSyncTarget`; interface in `FOLLOWCAM.H` |
| FollowCamera state      | SOURCES/FOLLOWCAM.CPP      | `FollowCamera`, `FollowCamBaseDist`; `FollowCamEffectiveDist` (spring arm, private to the file) |
| Distance by pitch       | SOURCES/FOLLOWCAM.CPP, FOLLOWCAM_MATH.H, FOLLOWCAM_CFG.H | `FollowCamPitchZoomDist` (host test in tests/camera), `FollowCamWantedDist`, `cam_pitch_zoom` cvar |
| Follow cam tuning       | SOURCES/FOLLOWCAM_CFG.H    | All `FOLLOW_CAM_*` build-time constants                                             |
| Ground clearance        | SOURCES/FOLLOWCAM.CPP, FOLLOWCAM_CFG.H | `FollowCamGroundPitch`, `FollowCamHeightPitchFor`, `FollowCamGround`, `FollowCamGroundClearance`, `cam_ground*` cvars |
| Orbit gesture state     | SOURCES/EXTFUNC.CPP        | `FollowCamAdoptAngle`, `FollowCamForgetManualGesture`, `ApplyManualCameraNudge`, `FollowCamOrbitLag`, `cam_glide` |
| Camera zone dispatch    | SOURCES/OBJECT.CPP         | `SetZoneCamera`, `ZONE_ON` / `ZONE_ACTIVE` / `ZONE_OBLIGATOIRE` (COMMON.H), `AllCameras` |
| Releasing a shot | SOURCES/FOLLOWCAM.CPP, SOURCES/OBJECT.CPP, SOURCES/PERSO.CPP | `FollowCamCenterView`, `FollowCamCanRelease`, `FollowCamShotReleased`, `ZONE_RELEASED` (COMMON.H), `cam_zone_release` cvar |
| Obstruction clearance | SOURCES/FOLLOWCAM.CPP, SOURCES/INTEXT.CPP, SOURCES/EXTFUNC.CPP, SOURCES/OBJECT.CPP | `FollowCamNeededPitch`, `FollowCamRenderExtraPitch`, `FollowCamObstructOwnsSearch`, `FollowCamObstructSettle`, `FollowCamObstructHidden`, `FollowCamObstructSeen`, `FollowCamIsRoof`, `FollowCamTurnBehind`, `cam_obstruct` cvar |
| Camera trace            | SOURCES/FOLLOWCAM.CPP      | `FollowCamTrace`, `camtrace` / `camnudge` console commands |
| A shot kept just out of its box | SOURCES/FOLLOWCAM.CPP, SOURCES/OBJECT.CPP, SOURCES/ZONE_GEOM.H | `FollowCamNoteHeldShot`, `FollowCamNearShotBox`, `FollowCamShotStays`, `ZonePointUnderOrOverBox` |
| A shot's loan | SOURCES/FOLLOWCAM.CPP, SOURCES/OBJECT.CPP | `FollowCamLendToShot`, `FollowCamPlayerTook`, `FollowCamForgetLoan`, `FollowCamInShotBox`, `FollowCamNoteShotAim`, `FollowCamHeightStep`, `cam_zone_return` / `cam_zone_anchor` / `cam_zone_height` cvars |
| Blending into and out of a shot | SOURCES/FOLLOWCAM.CPP, SOURCES/OBJECT.CPP, SOURCES/INTEXT.CPP, SOURCES/EXTFUNC.CPP, SOURCES/PERSO.CPP | `FollowCamSetView`, `FollowCamShotTookView`, `FollowCamShotAtOnce`, `FollowCamBlending`, `FollowCamBlendFromShown`, `FollowCamBlendCut`, `FollowCamCenterView`, `FollowCamWalkIntoScene`, `FollowCamBlendRiseStep`, `FollowCamBlendNeed`, `FollowCamLineBlocked`, `cam_shot_blend_ms` / `cam_sign_blend_ms` / `cam_center_blend_ms` cvars |
| The view between two steps | SOURCES/FOLLOWCAM.CPP, SOURCES/OBJ_INTERP.CPP, SOURCES/OBJECT.CPP, SOURCES/EXTFUNC.CPP, SOURCES/GRILLE.CPP | `FollowCamBetweenStep`, `FollowCamBetweenPlace`, `FollowCamSetSceneView`, `FollowCamSceneBegin`, `FollowCamSceneEnd`, `gfx_interp` cvar |
| World anchor | SOURCES/FOLLOWCAM.CPP, SOURCES/EXTFUNC.CPP | `FollowCamWorldAnchorStep`, `FollowCamWorldReturnStep`, `FollowCamWorldAnchorRebase`, `cam_world_anchor` / `cam_world_return` cvars |
| Angle arithmetic        | SOURCES/FOLLOWCAM_MATH.H   | `FollowCamAngleDiff`, `FollowCamTargetBetaFor`, `FollowCamPanForAngle`, `FollowCamRotStep`, `FollowCamEasePan`, `FollowCamEaseValue`, `FollowCamEaseLength`, `FollowCamEaseStepMs`, `FollowCamEaseVectorMs`, `FollowCamBlendWeight`, `FollowCamBlendValue`, `FollowCamBlendAngle`, `FollowCamBlendTurn`, `FollowCamBlendRiseAt`, `FollowCamBlendRiseFor`; host test in tests/camera |
| Eases paced by the clock | SOURCES/FOLLOWCAM.CPP, SOURCES/PERSO.CPP | `FollowCamEaseTick`, `FollowCamEaseRestart`, `FollowCamEaseLookAt`, `FollowCamNoteFrame`, `cam_ease_ms` / `cam_target_ms` cvars |
| Manual-override fade    | SOURCES/FOLLOWCAM.CPP, SOURCES/EXTFUNC.CPP | `FollowCamManualHold`, `FollowCamManualHoldFrames`, `autoFactor`, `cam_manual_hold` cvar |
| Settings table          | SOURCES/FOLLOWCAM.CPP, SOURCES/SETTINGS.H | `FollowCamSettings`, `SETTING_BEFORE`, `SETTING_BEFORE_NONE` |
| Config read/write       | SOURCES/PERSO.CPP          | `ReadConfigFile`, `WriteConfigFile`                                                 |
| Menu toggle             | SOURCES/GAMEMENU.CPP       | `GereAdvancedOptionsMenu`                                                           |

## Cross-references

- [CAMERA.md](CAMERA.md): the player's guide, controls and the behaviour settings.
- [ZONES.md](ZONES.md): camera zone fields and the `Info7` flag word.
- [CONTROLLER.md](CONTROLLER.md): the manual camera's input sources.
- [CONSOLE.md](CONSOLE.md): `camtrace` and its fields, `camnudge`, `zonelist`, `settings_before`.
- [TESTING.md](TESTING.md): the camera fixtures.
- [CONTROL.md](CONTROL.md): driving the camera headlessly.
- [CONFIG.md](CONFIG.md): the `FollowCamera` key.
- [LIFECYCLES.md](LIFECYCLES.md): scene load phase 6 initialises the camera; main loop step 7 is `AffScene`.
