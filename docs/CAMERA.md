# Camera

Outdoors, LBA2 Classic Community has two cameras. The **classic camera** is the original game's: it sits at fixed angles and jumps when Twinsen walks off screen. The **Auto camera** is a community addition: a third-person camera that follows behind Twinsen and that you can orbit, tilt and zoom. It is off by default. Interiors keep the original isometric view with either camera; an experimental interior follow, off by default, keeps Twinsen in the middle of it (see [Interiors](#interiors)).

How the cameras work inside the engine is in [CAMERA_INTERNALS.md](CAMERA_INTERNALS.md).

## Switching it on

- In the game: Options → Advanced options → Camera → **Outdoors: Auto** (it reads **Outdoors: Original** when it is off).
- In the console (`F12`): `cam_follow 1`, or `cam_follow 0` for the classic camera.
- In `lba2.cfg`: `FollowCamera: 1`.

The choice is saved and applies to every save game.

## Controls

These work outdoors with the Auto camera on.

| Action | Keyboard | Mouse | Gamepad |
| --- | --- | --- | --- |
| Orbit round Twinsen | `[` / `]` | drag with the right button | right stick left / right |
| Tilt up and down | numpad `+` / `-`, or Page Up / Page Down | drag with the right button | right stick up / down |
| Zoom in / out | numpad `/` / `*` | wheel | none (see `cam_pitch_zoom` below) |
| Put the camera behind Twinsen | Enter | middle button | B |
| Quarter turn | Backspace | none | none |

Tilt and the quarter turn can be rebound in Options → Keyboard; the orbit and zoom keys are fixed. Mouse and stick sensitivity, inversion and the dead zone are in [CONTROLLER.md](CONTROLLER.md).

The zoom is not saved: it starts at the middle distance in every session, and Enter puts it back there. Your tilt is saved with the game. A steep view that the classic camera took over a house, or that a scripted shot had, is in the save too, and the Auto camera does not keep it.

## What the Auto camera does

- **It holds its direction when Twinsen turns.** Turning on the spot, or a boat turning under him, does not swing the camera round. As he walks it comes back behind him, sooner the faster he goes, and stops exactly behind him. With `cam_world_anchor 0` it comes round behind him as he turns instead, in about a second, the pace of the 2022 Classic release's auto camera.
- **While you turn it, it obeys only you.** With the stick held, or the mouse dragging, the camera turns at your speed and your way whatever Twinsen does under it, with either value of `cam_world_anchor`.
- **The angle you set.** Orbit the camera and it stays there for a moment, then comes back behind Twinsen as he walks. With `cam_hold_angle 1` it stays until you press Enter.
- **The view trails Twinsen** a little while he runs and settles after he stops.
- **Scripted camera shots.** Many outdoor places have a camera shot placed by the game's designers. A shot that holds the view takes it while Twinsen is inside its area, gliding in and out rather than cutting. When he leaves, the camera eases back to the angle and tilt you had before. With `cam_zone_release 1`, putting the camera behind Twinsen (Enter, the middle button or B) while a shot has the view gives it back to you at once, until he leaves the area. Shots that only fire once do not take the view while you are steering.
- **Signs.** A sign that shows a place opens its text at once, and the camera glides to that place behind it. With `cam_text_glide 0` it cuts there instead. When you close it, the camera glides back to Twinsen.
- **Dips in the ground.** Where the path dips out of a shot's area for a few steps, or climbs over it, the shot stays on screen, as with the classic camera. Move the camera and it is yours at once.
- **Buildings.** Coming out of a door, the camera starts straight behind Twinsen.
- **Things in the way.** When a building, a bridge or a hill comes between the camera and Twinsen, the camera tilts or rises over it while it is in the way, then eases back. Where that does not bring him into view, it eases back down, and if he stays hidden it turns round behind him.
- **High resolutions.** In a tall window the camera moves in closer and looks down more steeply, so Twinsen does not shrink into a frame full of sky. It is tuned for about 720 lines; at 1080 the framing is still experimental.
- **Movie cameras.** With Options → Advanced options → **Movie camera** off, the shots that fire once are skipped entirely, with either camera.

## Settings

Each behaviour above is a setting you can switch off to get the camera as it was before it. Change one in the console with `name value`, for example `cam_shot_blend_ms 0`. Always type the value: a name typed alone switches the setting over. Console changes are written to `lba2.cfg` when the game exits. You can also edit `lba2.cfg` while the game is closed.

When a default changes, an `lba2.cfg` written by an earlier version moves to it once, on the first start: a setting still at the earlier default takes the new one, and a value you changed is kept. The `FollowCamDefaults` line records which defaults the file has been moved to, so what you set after that stays.

| Console | `lba2.cfg` key | Default | What it does | Off gives |
| --- | --- | --- | --- | --- |
| `cam_follow` | `FollowCamera` | 0 | The Auto camera itself | the classic camera |
| `cam_hold_angle` | `FollowCamHoldAngle` | 0 | 1: keeps the angle you orbit to until you press Enter | comes back behind Twinsen as he walks, paced by `cam_world_return` |
| `cam_ease_ms` | `FollowCamEaseMs` | 300 | How quickly the camera comes round behind Twinsen, in milliseconds (600 is the earlier pace) | 0: the earlier per-frame follow, which can stop up to a degree short |
| `cam_target_ms` | `FollowCamTargetMs` | 300 | How far the view trails Twinsen, in milliseconds | 0: the view pinned to him |
| `cam_shot_blend_ms` | `FollowCamShotBlendMs` | 900 | Glide into and out of a scripted shot, in milliseconds (indoors too, with the interior follow) | 0: a cut |
| `cam_sign_blend_ms` | `FollowCamSignBlendMs` | 0 | **Experimental.** Glides back from the place a sign shows over this many milliseconds when you close it, 600 for example, whatever `cam_shot_blend_ms` is | 0: as long as `cam_shot_blend_ms` |
| `cam_text_glide` | `FollowCamTextGlide` | 1 | The camera keeps gliding behind a text: into the place a sign shows, and when somebody speaks while it is on its way | 0: a sign's place is cut to, and a glide waits until the text is closed |
| `cam_center_blend_ms` | `FollowCamCenterBlendMs` | 0 | **Experimental.** Glides behind Twinsen over this many milliseconds, 400 for example, when you put the camera there (Enter, the middle button or B) | 0: a cut |
| `cam_zone_return` | `FollowCamZoneReturn` | 1 | Gives your angle and tilt back after a shot | the shot's angle stays until you move the camera |
| `cam_zone_skip` | `FollowCamZoneSkip` | 1 | Shots that fire once leave you alone while you steer | they take the view for a moment |
| `cam_zone_height` | `FollowCamZoneHeight` | 1 | Keeps a scripted shot's view off the ground: aims higher under a flat shot, tilts up over a hill behind Twinsen | the bottom of the frame can show the ground missing or go black |
| `cam_zone_release` | `FollowCamZoneRelease` | 0 | **Experimental.** Enter, the middle button or B inside a scripted shot takes the view back from it, behind Twinsen, after a moment more of the shot, until he leaves the shot's area and comes in again | a shot that holds the view keeps it until Twinsen leaves |
| `cam_scene_carry` | `FollowCamSceneCarry` | 1 | Starts behind Twinsen out of a building; keeps your angle between two outdoor scenes a script changes | the camera arrives to one side and swings round |
| `cam_obstruct` | `FollowCamObstruct` | 1 | Tilts over what hides Twinsen only while it is in the way, and over what is in the way of a glide between two shots | a steep tilt can stay after it is clear |
| `cam_see_past` | `FollowCamSeePast` | 1 | Houses, trees and other scenery that hide Twinsen turn see-through and the view stays level. Hills still tilt it. Needs `cam_obstruct` and `fix_near_scenery` | the camera tilts over scenery too |
| `cam_ground` | `FollowCamGround` | 1 | Tilts up to stay out of a hill beside the camera, and over one between it and Twinsen | a hill can hide him or fill the picture with black |
| `cam_world_anchor` | `FollowCamWorldAnchor` | 1 | Holds a direction in the world: Twinsen turns, the camera does not. With `cam_hold_angle 0` it comes back behind him as he walks, paced by `cam_world_return` (700) | the camera turns with Twinsen |
| `cam_world_return` | `FollowCamWorldReturn` | 700 | How much ground Twinsen covers before the camera is back behind him: nearly there after three times this many world units. At a run, a quarter turn takes about 1.3 seconds at 700, 2 at 1400 and 3.6 at 2800. Works only with `cam_world_anchor 1` and `cam_hold_angle 0` | 0: the camera stays where it is until you turn it or press Enter |
| `cam_zone_anchor` | `FollowCamZoneAnchor` | 0 | **Experimental.** Inside a shot that fires once, holds the shot's angle as Twinsen turns | |
| `cam_pitch_zoom` | `FollowCamPitchZoom` | 0 | **Experimental.** Tilting the camera down below its usual tilt brings it in closer to Twinsen, raising it takes it back out to your zoom and no further. On a gamepad, which has no zoom, that is a close view on the right stick | the tilt leaves the distance alone |
| `cam_world_leash` | `FollowCamWorldLeash` | 0 | **Experimental.** A softer way back, in place of `cam_world_return`: the camera turns toward where Twinsen is heading, faster the more he runs across the view, and not at all while he runs toward it or away from it. At 100 it turns as if he pulled it along behind him; at 300, a good value to try first, three times as fast, and a quarter turn of his comes round in about four seconds at a run. Up to 500. Needs `cam_world_anchor 1` and `cam_hold_angle 0` | 0: it comes back behind him as he walks |

`settings_before cam_` in the console switches off, at once, every behaviour added since the Auto camera first shipped: the rows from `cam_ease_ms` to `cam_see_past`, `cam_text_glide`, `cam_world_anchor` and the experimental `cam_zone_anchor`, `cam_pitch_zoom` and `cam_world_leash`. The finer tuning values (`cam_ground_clear`, `cam_obstruct_hurry`, `cam_manual_hold`, `cam_recenter_*`) are described in [CAMERA_INTERNALS.md](CAMERA_INTERNALS.md), and `help <name>` in the console explains any of them.

A session recording carries the camera settings it was made with. A replay uses them for its length and then gives yours back.

## Interiors

Indoors the view is the original isometric one, and it moves only when Twinsen nears the edge of the screen. The **interior follow** is an experimental community addition, contributed by SIN, that keeps him in the middle instead: the room slides under him as he walks rather than jumping a brick at a time. Camera shots placed by the game's designers still hold their rooms, and the view glides into and out of them: over `cam_shot_blend_ms` at least, and longer when it has far to go, so it never moves much faster than Twinsen walks. A room opens on the view it keeps, without sliding. It works with either outdoor camera and is off by default.

- In the game: Options → Advanced options → Camera → **Indoors: Auto** (it reads **Indoors: Original** when it is off).
- In the console (`F12`): `cam_interior 1`, or `cam_interior 0` for the original view.
- In `lba2.cfg`: `FollowCameraInterior: 1`.

With the interior follow on, the right stick **looks toward a corner** of the screen, to see more of the room on that side:

- Push the stick toward a corner and let it go: the view moves that way, until Twinsen stands on the other side, a quarter of the picture from its edge and a third or so from its top or bottom. It stays there.
- Push it another way to look there. Enter (B on a gamepad) puts him back in the middle.
- Straight up, down or sideways picks nothing.

It only moves the view; nothing turns. The corner is kept from room to room, in the next session and by a load, like the other camera settings. A camera shot, a cutscene and the labyrinth have the view to themselves, and it glides back to the corner after them. The mouse has no part in it; without a gamepad the corner is chosen in the menu or the console:

- In the game: Options → Advanced options → Camera → **Indoors view**, which is there while Indoors is on Auto.
- In the console: `cam_interior_look`, 0 for the middle (the default), 1 top left, 2 top right, 3 bottom left, 4 bottom right.
- In `lba2.cfg`: `FollowCamInteriorLook`, the same numbers.

`cam_stick_analog 0` takes the stick away from both cameras and leaves it its bindings. `settings_before cam_` switches the interior follow off with the rest, and puts him back in the middle.

## Known limitations

- Outside the Dome of the Slate, the camera can end up inside the Dome and look straight down.
- From a raised angle outside the Dome of the Slate, the sky's colour can show through the Dome's wall ([#735](https://github.com/LBALab/lba2-classic-community/issues/735)). Its model has a rectangular gap in the wall, behind the plaque beside the door, with nothing behind it: the original's angles hide it. A face of the wall also goes missing whole when one of its corners is behind the camera, as the engine drops such a polygon instead of cutting it.
- The textures on buildings and objects bend and slide as the camera moves, the Dome's wall most of all. They are drawn as in the original, whose camera moves too little to show it. **Perspective textures** in More options corrects them (`gfx_perspective 1` in the console, `PerspectiveTextures: 1` in `lba2.cfg`).
- The camera can clip into scenery, and scenery that the obstruction check does not see can hide Twinsen for a few frames ([#363](https://github.com/LBALab/lba2-classic-community/issues/363)).
- Crossing the edge between two outdoor scenes moves Twinsen and the camera a short step forward in one frame. It comes from the original game ([#707](https://github.com/LBALab/lba2-classic-community/issues/707)).
- At 1080 lines and above, the framing is still being tuned.

## See also

- [CONTROLLER.md](CONTROLLER.md): mouse and gamepad camera settings.
- [CONSOLE.md](CONSOLE.md): the console, and `camtrace` for logging what the camera does.
- [CONFIG.md](CONFIG.md): `lba2.cfg`.
- [CAMERA_INTERNALS.md](CAMERA_INTERNALS.md): how it works, for contributors.
