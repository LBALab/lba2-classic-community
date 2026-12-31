#pragma once
/* Build-time tuning constants for Auto camera (FollowCamera global; community addition).
 * This follow camera was never part of the original game.
 * Change these values to adjust camera feel without touching the logic. */

/* Zoom arm recovery (FollowCamEffectiveDist vs FollowCamBaseDist) ----------*/
#define FOLLOW_CAM_SPRING_RECOVER 200 /* move effective arm toward chosen zoom per frame */

/* Rotation lag (BetaCam lerp) -----------------------------------------------*/
#define FOLLOW_CAM_ROT_DIVISOR 36   /* lerp denominator (higher = slower) */
#define FOLLOW_CAM_ROT_MIN_STEP 3   /* minimum BetaCam step per lerp tick (units) */
#define FOLLOW_CAM_ROT_THRESHOLD 10 /* snap BetaCam when within this many units of target */

/* Rotation lag paced by the clock ---------------------------------------------*/
/* The divisor above is a share of what is left per frame, so the camera takes
 * the same number of frames to come round behind the hero at any frame rate: a
 * quarter turn is within 5% in 1.7 s at 60 frames a second and 3.4 s at 30.
 * With cam_ease_ms above 0 the share follows the game clock and the turn takes
 * the same time at any rate. The value is the ease's time constant in
 * milliseconds. 300 is what the 2022 Classic release eases its auto camera
 * with, 600 is the pace the divisor gives at 60 frames a second, and 0 goes
 * back to the divisor. An orbit the player is driving keeps its own lerp. */
#define FOLLOW_CAM_EASE_MS_DEFAULT 300
#define FOLLOW_CAM_EASE_MS_MAX 5000
#define FOLLOW_CAM_EASE_DT_MAX 100 /* the longest frame an ease is paced by (ms), so a stall is not spent in one step */
/* The speed (units a second) from which the timed yaw ease brakes evenly to a
 * stop (FollowCamEaseLength). Higher brings the camera home sooner and brakes from
 * farther out. 400 keeps cam_ease_ms's pace: at 600 ms a quarter turn is within 5%
 * in nine tenths of the time the divisor takes at 60 frames a second. */
#define FOLLOW_CAM_ROT_BRAKE_RATE 400

/* Look-at point ----------------------------------------------------------------*/
/* The camera looks at a spot DISTANCE_VISEE ahead of the hero, and that spot is
 * pinned to him: it starts and stops on the frame he does. With cam_target_ms
 * above 0 the spot the camera looks at trails it and catches up with that time
 * constant, as the 2022 Classic release's does (300 there), so the hero leads
 * the frame a little while he runs and the view settles after he stops. 0 pins
 * it to him again. */
#define FOLLOW_CAM_TARGET_MS_DEFAULT 300
#define FOLLOW_CAM_TARGET_BRAKE_RATE 600 /* the speed from which it brakes to a stop on its spot (world units a second) */
/* A spot that moved further than this between two updates was not walked there:
 * the hero crossed the seam between two outdoor scenes, which renumbers the
 * world under him, or was placed somewhere. What the look-at point trails by is
 * held as it was and the camera moves with him, as it does when pinned. Two
 * bricks: at the longest update an ease is paced by, that is twenty bricks a
 * second, several times what anything in the game is carried at. */
#define FOLLOW_CAM_TARGET_JUMP 1024

/* Pan drift (AddBetaCam drift toward 0 after [ / ] released) ----------------*/
/* Defaults for the runtime FollowCamReengageFrames / FollowCamDriftDivisor globals
 * (cvar cam_recenter_delay / cam_recenter_drift, cfg keys of the same name). */
#define FOLLOW_CAM_REENGAGE_FRAMES_DEFAULT 60 /* grace frames before follow re-centers after a manual pan (about 1.0s at 60fps) */
#define FOLLOW_CAM_DRIFT_DIVISOR_DEFAULT 24   /* drift denominator: about 4% per frame (higher = gentler, slower ease-back) */
#define FOLLOW_CAM_DRIFT_MIN_STEP 3           /* minimum AddBetaCam step per drift tick (units) */
#define FOLLOW_CAM_DRIFT_THRESHOLD 5          /* snap AddBetaCam to 0 within this many units */

/* Manual-override hold (pitch / distance auto-correction) --------------------*/
/* cam_ground tilts the view up on top of the player's own tilt. Any manual
 * camera nudge takes the margin it keeps over a hill (cam_ground_clear) down to
 * nothing and it eases back to full over this many frames, so a player looking
 * low past a hill gets as low as the hill lets him. The view stays out of the
 * ground all the same.
 * Seeds the runtime FollowCamManualHoldFrames global (cvar cam_manual_hold). */
#define FOLLOW_CAM_MANUAL_HOLD_DEFAULT 45 /* frames the margin takes to come back after a manual camera nudge (~0.75s) */
/* Ceiling on the above. Ten seconds at 60fps, matching the re-engage delay's
 * bound, and low enough that the fade's `hold * 100` cannot leave S32. */
#define FOLLOW_CAM_MANUAL_HOLD_MAX 600

/* Scene changes ---------------------------------------------------------------*/
/* What the Auto camera does on arriving in an outdoor scene, other than by
 * walking across the seam between two of them (that already carries over).
 * Off, an ordered change (a script's, the console's) recentres: the pan goes to
 * zero and the pitch to the preset, whatever the player had set. A door out of
 * an interior leaves the yaw where the last outdoor scene left it, so the camera
 * swings round to the hero, and takes its pitch from the classic obstruction
 * search's one-off answer. On, the scene change leaves the pitch alone, keeps
 * the pan between two outdoor scenes and sends it home out of an interior, and
 * the camera starts behind the hero at that pan, with nothing left to swing
 * through. On by default. cvar cam_scene_carry. */
#define FOLLOW_CAM_SCENE_CARRY_DEFAULT 1

/* Camera zones ----------------------------------------------------------------*/
/* Whether a scripted shot that only latches takes the view from a player who is
 * steering. Off, it does, as under the classic camera: the camera cuts to the
 * shot once on entry and hold-angle keeps it there. On, such a zone is left
 * unfired while the Auto camera has the view outdoors and the hero is under
 * manual control. A forced zone, an interior's, and one entered by a hero a
 * script is moving fire as before. On by default. cvar cam_zone_skip. */
#define FOLLOW_CAM_ZONE_SKIP_DEFAULT 1

/* Hold-angle (free-camera) mode ---------------------------------------------*/
/* When on, the manual camera rotation (AddBetaCam) is never auto-recentered
 * while walking; it holds until the scene changes or the player hits Center
 * camera (Enter / gamepad B), like a free third-person camera. Off restores the
 * classic lazy drift-back, or with the world anchor the return paced by distance
 * walked. Off by default, so the anchored camera comes back behind the hero.
 * cvar cam_hold_angle. */
#define FOLLOW_CAM_HOLD_ANGLE_DEFAULT 0

/* World anchor -----------------------------------------------------------------*/
/* What the camera's horizontal angle is held against. Off, it is an offset from
 * the hero's facing (AddBetaCam), so when he turns the camera comes round with
 * him once any grace after a pan has run out, and hold-angle holds that offset.
 * On, it holds a direction in the world: the hero turns under the camera and it
 * stays where it is, and only the player turns it (orbit, the pan keys, the
 * quarter-turn key, Center camera). On by default. cvar cam_world_anchor.
 *
 * cam_hold_angle still decides whether the direction is held for good. With it
 * off, the camera comes back behind the hero as he walks forward, by distance
 * rather than by time: turning on the spot or standing still leaves it where it
 * is, and a run brings it round sooner than a walk. cam_world_return is that
 * distance, in world units walked, as a time constant is in milliseconds: about
 * 95% of the way round after two and a half of them. Walking backwards does not
 * pull. */
#define FOLLOW_CAM_WORLD_ANCHOR_DEFAULT 1
#define FOLLOW_CAM_WORLD_RETURN_DEFAULT 700
#define FOLLOW_CAM_WORLD_RETURN_MAX 20000
/* The rate from which the pull brakes to a stop, in angle units per 1000 units
 * walked: 400 at the default. It scales with the setting, so it takes over at the
 * same angle from behind him (280 units, 25 degrees) whatever the setting is, and
 * every value gives one curve over more or less ground. */
#define FOLLOW_CAM_WORLD_RETURN_BRAKE_RATE(units) (400 * FOLLOW_CAM_WORLD_RETURN_DEFAULT / (units))

/* World leash ------------------------------------------------------------------*/
/* With cam_world_leash above 0 the camera is on a leash in place of the return
 * above: it turns toward the way the hero goes by the sideways part of his motion
 * over the leash's length. Running across the view turns it steadily toward his
 * path, running toward the camera or away from it does not, and it ends up behind
 * him only if he keeps going the same way.
 *
 * The value is how many times as fast as the plain geometry that is, in percent.
 * At 100 the leash is as long as the camera is far, as though he pulled it along
 * behind him. At a run and the resting arm that is at most about 12 degrees a
 * second, so after a quarter turn of his the camera takes 12 seconds to come within
 * ten degrees of his path. At 300 it takes four. A camera zoomed in turns sooner.
 *
 * At the maximum and the closest zoom the leash is 1400 units, about the longest
 * move an update takes for walking (FOLLOW_CAM_TARGET_JUMP on both axes). Much
 * shorter, such a move could turn the view past his path. cvar cam_world_leash. */
#define FOLLOW_CAM_WORLD_LEASH_DEFAULT 0
#define FOLLOW_CAM_WORLD_LEASH_MAX 500

/* Scripted shots (camera zones) --------------------------------------------*/
/* A camera zone re-aims the view to an authored shot. The Auto camera keeps what
 * the shot left behind: the yaw as an offset from the hero's facing, and the
 * pitch as authored, until the player moves the camera or the scene changes.
 * These two treat the shot as a loan instead. cam_zone_return is on by default;
 * cam_zone_anchor is a prototype and off. With cam_zone_skip on as well, the
 * shots this reaches in play are the ones that hold the view, and one that
 * latches only when a script is moving the hero.
 *
 * cam_zone_return: when the hero leaves the shot's box, ease the yaw offset and
 * the pitch back to what the Auto camera had before the shot fired. Whatever the
 * player set by hand in the meantime is theirs and is not given back.
 *
 * cam_zone_anchor: while the hero is inside the box of a shot that fires once
 * and latches, hold the shot's authored world yaw as the classic camera does,
 * rather than carrying it round as an offset from wherever the hero is facing. */
#define FOLLOW_CAM_ZONE_RETURN_DEFAULT 1
#define FOLLOW_CAM_ZONE_ANCHOR_DEFAULT 0

/* The boxes of the shots that hold the view stand over sloping ground, and in
 * places it dips under the floor of one or rises over its top: walking on, the
 * hero is out of the box for a moment and then in the next one, or in the same
 * one again. There the shot on screen stays, as it does with the classic camera,
 * while he is no more than FOLLOW_CAM_SHOT_REACH under or over such a box and no
 * further than FOLLOW_CAM_SHOT_GAP, along the ground, from where he left the last
 * one. Past either, and at once where he walks out of the side of a box, the Auto
 * camera takes the view back. No shot starts this way, and the player's own camera
 * input ends it at once.
 *
 * Both are from the retail outdoor scenes. The trail from the graveyard to the
 * School of Magic (scene 61) runs up to 255 under the floors of its boxes, and the
 * widest way across such a dip, there, is 1,498. The nearest ground under or over a
 * box that is a place of its own, the bank beside the covered bridge of scene 97,
 * is 458 under it at its highest. */
#define FOLLOW_CAM_SHOT_REACH 384 /* world units up or down: one and a half brick heights */
#define FOLLOW_CAM_SHOT_GAP 1536  /* world units along the ground: three bricks */

/* cam_zone_height (on): a lent shot keeps its yaw and pitch but not
 * its look-at point or distance, so the Auto camera swings its own boom about
 * the hero's feet at the shot's pitch. A shot authored low about a raised point
 * (the Desert Island beach of the demo: 2.4 degrees about a point 1,100 over the
 * sand) puts the eye 740 over the ground, where the near terrain is not drawn.
 * With this on, while the hero is in the box and the pitch is still the shot's,
 * the Auto camera aims higher until the eye is FOLLOW_CAM_ZONE_HEIGHT_FLOOR over
 * the ground under the hero, but never higher than the shot aimed above the
 * ground under its look-at (at most FOLLOW_CAM_ZONE_HEIGHT_MAX_LIFT): a shot steep
 * enough to keep the eye up, or one aimed at something far off and high (the
 * harbour of the demo's scene 209), changes nothing. And while anything of a
 * shot is still lent, the pitch is raised as far as it takes to keep the eye
 * FOLLOW_CAM_ZONE_HEIGHT_FLOOR over the ground under it and the line to the hero
 * cam_ground_clear over the ground between them: a hill behind the hero, or the
 * swing a lent yaw makes when he turns. Both are render only and ease in and out
 * with a time constant of FOLLOW_CAM_ZONE_HEIGHT_EASE_MS. */
#define FOLLOW_CAM_ZONE_HEIGHT_DEFAULT 1
#define FOLLOW_CAM_ZONE_HEIGHT_FLOOR 1500
#define FOLLOW_CAM_ZONE_HEIGHT_MAX_LIFT 4096
#define FOLLOW_CAM_ZONE_HEIGHT_EASE_MS 130
#define FOLLOW_CAM_ZONE_HEIGHT_BRAKE_RATE 130 /* the speed from which the lift (world units) and the pitch (angle units) brake to a stop, a second */
#define FOLLOW_CAM_RETURN_YAW_MIN_STEP 3      /* minimum AddBetaCam step per frame of the return (units) */
#define FOLLOW_CAM_RETURN_PITCH_MIN_STEP 1    /* minimum AlphaCam step per frame of the return (units) */

/* cam_zone_release: Center camera inside a scripted shot's box. Off, a shot that
 * holds the view does not answer it. On, the shot gives the view back, behind the
 * hero, and leaves it there until he goes out of its box and comes in again.
 * cvar cam_zone_release. */
#define FOLLOW_CAM_ZONE_RELEASE_DEFAULT 0
#define FOLLOW_CAM_RELEASE_HOLD_MS 600 /* how long the shot stays after Center camera, before the view glides out of it */

/* cam_shot_blend_ms: a shot taking the view from the Auto camera, and the Auto
 * camera taking it back, is a cut of every camera parameter at once: the look-at
 * point, the distance, the yaw and the pitch. With this above 0 the frame shows
 * a blend from the view on screen to the new one instead, over this many
 * milliseconds, eased in and out. 0 is the cut. 900 by default, from a player's
 * play test. */
#define FOLLOW_CAM_SHOT_BLEND_MS_DEFAULT 900
#define FOLLOW_CAM_SHOT_BLEND_MS_MAX 5000
/* On its way between two views a blend passes over ground neither of them was
 * written for. Where a cliff would hide the hero, the pitch rises over it: by
 * nothing at either end of the blend and by the whole rise in its middle, so
 * both views are still met as they are. The line from the eye to him is tried at
 * RISE_POINTS places along the blend, every RISE_STEP units of it, and the pitch
 * by RISE_TILT at a time, no steeper than FOLLOW_CAM_OBSTRUCT_CLIMB_PITCH. No
 * rise is over RISE_MAX, and one asked for after the start is eased in over
 * RISE_MS. */
#define FOLLOW_CAM_BLEND_RISE_POINTS 16
#define FOLLOW_CAM_BLEND_RISE_STEP 256
#define FOLLOW_CAM_BLEND_RISE_TILT 24
#define FOLLOW_CAM_BLEND_RISE_MAX 500
#define FOLLOW_CAM_BLEND_RISE_MS 150
#define FOLLOW_CAM_BLEND_RISE_MIN_RATE 60 /* slowest it is eased, angle units a second */
/* Indoors the same setting is the SHORTEST glide: a longer one gets 6 ms a pixel, so its top speed
 * is a quarter of a pixel a millisecond (4 a frame at 60 Hz, a little over the follow's while he
 * runs), up to 1.5 s. Measured in play: hand-overs of 60 to 340 pixels, all in 600 ms before. */
#define FOLLOW_CAM_ISO_GLIDE_MS_PER_PX 6
#define FOLLOW_CAM_ISO_GLIDE_MAX_MS 1500

/* cam_sign_blend_ms: a sign's shot is shown at once, and closing the message
 * blends back from it. With this above 0 that blend takes this many milliseconds
 * whatever a zone's shot takes: a slow one suits the turn into a shot the hero
 * walks through, but after a sign the player waits for it. 0 is
 * cam_shot_blend_ms, for one length throughout. */
#define FOLLOW_CAM_SIGN_BLEND_MS_DEFAULT 0

/* cam_text_glide: a glide goes on behind a text, and a sign's shot is glided
 * into. A frame of it costs what one of the camera turning does. */
#define FOLLOW_CAM_TEXT_GLIDE_DEFAULT 1

/* cam_center_blend_ms: Center camera puts every camera parameter behind the hero
 * at once, as a shot does. With this above 0 the frame blends there from the view on
 * screen over this many milliseconds, by the same blend as a shot's. A length of
 * its own, since a player who asks for the view waits for it. 0 is the cut. */
#define FOLLOW_CAM_CENTER_BLEND_MS_DEFAULT 0

/* Elevation (AlphaCam) — applies when Auto camera (FollowCamera) is on -----*/
#define FOLLOW_CAM_ALPHA_MIN 150 /* minimum elevation angle */
#define FOLLOW_CAM_ALPHA_MAX 600 /* maximum elevation angle */
#define FOLLOW_CAM_ALPHA_STEP 5  /* elevation change per numpad +/- key press */

/* Zoom (numpad * / /) — adjusts default arm distance -----------------------*/
#define FOLLOW_CAM_ZOOM_STEP 200  /* distance change per frame while key held */
#define FOLLOW_CAM_DIST_MIN 7000  /* closest the player can zoom in (must clear hero mesh) */
#define FOLLOW_CAM_DIST_MAX 20000 /* furthest the player can zoom out */
/* Resting arm length: the midpoint of the two VueCamera presets
 * (DefVueDistance[0]=10500, DefVueDistance[1]=17000). Set on the first frame and
 * restored by Center camera, so this is the zoom a player returns to. Unlike the
 * rest of this header it expands to engine state, so it is usable only where
 * DefVueDistance is declared. */
#define FOLLOW_CAM_INITIAL_DIST ((DefVueDistance[0] + DefVueDistance[1]) / 2)

/* cam_pitch_zoom: the arm's length follows the pitch. At FOLLOW_CAM_PITCH_ZOOM_FULL
 * and above it is the player's zoom, as with the setting off; below, it shortens
 * down to FOLLOW_CAM_ALPHA_MIN. The first is the lower of the two presets
 * (DefAlphaCam[0]), a literal so this header stays standalone for tests/camera:
 * every view a recentre gives is the one it gives with the setting off, and only a
 * camera tilted below it comes closer.
 *
 * FOLLOW_CAM_PITCH_ZOOM_NEAREST is the arm it does not go under by itself, and
 * FOLLOW_CAM_PITCH_ZOOM_LOW_PERCENT how much of what the zoom has past that is left
 * at the lowest pitch, so the zoom still counts there. From the resting 13,750 it
 * comes down to 10,350, which draws the hero a third larger. The zoom's own nearest,
 * 7,000, is no good for this: at the lowest pitch an arm much under 9,500 has the eye
 * so low that the ground close to it is not drawn, and the bottom of the picture is
 * black, on level ground too. A player who zooms in that far gets the view he asked
 * for, at any pitch. Off by default. */
#define FOLLOW_CAM_PITCH_ZOOM_DEFAULT 0
#define FOLLOW_CAM_PITCH_ZOOM_FULL 300
#define FOLLOW_CAM_PITCH_ZOOM_NEAREST 9500
#define FOLLOW_CAM_PITCH_ZOOM_LOW_PERCENT 20
/* The arm trails the pitch with this time constant, so that where the pitch it
 * follows jumps (the setting switched on, the player tilting a camera that is at a
 * shot's pitch) the camera glides there and does not cut. */
#define FOLLOW_CAM_PITCH_ZOOM_EASE_MS 120
#define FOLLOW_CAM_PITCH_ZOOM_BRAKE_RATE 1000 /* the speed from which the arm brakes to a stop (world units a second) */

/* Interior follow (FollowCamInterior) ---------------------------------------*/
/* Community addition, off by default like the exterior Auto camera it is named beside. On, the
 * ISOMETRIC view keeps the hero in the middle of the picture instead of waiting for him to reach the
 * screen margin: the eye is placed on his own position every frame, so the room slides past him at
 * exactly his walking speed, the way the exterior camera's does. The TILE it is drawn from still moves
 * a brick at a time (`FollowCamIsoStep`, FOLLOWCAM_MATH.H) -- that is what the brick window and the
 * lattice are anchored to -- but the eye does not wait for it.
 * There is no angle to lerp here and nothing to zoom: an interior's camera is a position, and this is
 * the switch that keeps it on the hero. The classic margin behaviour is unchanged when this is off. */
#define FOLLOW_CAM_INTERIOR_DEFAULT 0
/* How far the eye may be from its tile before the view is CUT rather than moved there: walking never
 * takes it more than a brick away, since it sits on the hero, so anything further came from the tile
 * being moved by something else (a respawn, a savegame load, a script re-pointing the camera), which
 * is a deliberate placement and gets placed rather than glided. Two bricks, and a literal rather than
 * `2 * SIZE_BRICK_XZ` so this header stays standalone for tests/camera: a brick is 512 units across
 * and 256 up, so this is two across and four up. */
#define FOLLOW_CAM_ISO_LAG_CUT 1024

/* Where the interior follow looks (FollowCamInteriorLook): at the hero, in the middle of the picture, or
 * toward one of its corners, so that the way he is walking has the room. He stands on the other side. */
#define FOLLOW_CAM_LOOK_MIDDLE 0
#define FOLLOW_CAM_LOOK_TOP_LEFT 1
#define FOLLOW_CAM_LOOK_TOP_RIGHT 2
#define FOLLOW_CAM_LOOK_BOTTOM_LEFT 3
#define FOLLOW_CAM_LOOK_BOTTOM_RIGHT 4
#define FOLLOW_CAM_INTERIOR_LOOK_DEFAULT FOLLOW_CAM_LOOK_MIDDLE
/* How far off the middle he then stands, in ten-thousandths of the picture's width and height, and it is
 * his feet that do: at a quarter of the width from either side, and at 30% or 68% of the
 * height. 480 lines are what those two are for. He is 87 pixels tall, so at 144 his head clears the 40
 * pixels of a cutscene's bar, and at 326 his feet are clear of the dialogue box, whose top is at 342. */
#define FOLLOW_CAM_LOOK_SIDE 2500
#define FOLLOW_CAM_LOOK_UP 2000
#define FOLLOW_CAM_LOOK_DOWN 1800
/* How long the view takes from one to another, whoever picked it. A shot's glide is no measure for it:
 * at 0.9 to 1.5 s a player pushed the stick again before the view was there. */
#define FOLLOW_CAM_LOOK_MS 400
/* The right stick's push that picks a corner, in its own units (32767 is all the way): past two thirds
 * of its travel, where a push has a direction, and let go again under one third. */
#define FOLLOW_CAM_LOOK_STICK_PUSH 21845
#define FOLLOW_CAM_LOOK_STICK_LET_GO 10922

/* Horizontal pan keys [ ] ---------------------------------------------------*/
#define FOLLOW_CAM_PAN_STEP 30 /* AddBetaCam change per [ / ] key press per frame */

/* Orbit follow-through ------------------------------------------------------*/
/* Percentage of the orbit speed that survives each frame once the player lets go
 * of the stick: the camera eases to a stop over a few frames instead of halting
 * on the frame the stick centres. 0 disables it (halt on release). The mouse has
 * none: its orbit ends where the pointer put it. */
#define FOLLOW_CAM_ORBIT_GLIDE_DEFAULT 75
#define FOLLOW_CAM_ORBIT_GLIDE_MAX 95 /* above this the tail outstays its welcome */
#define FOLLOW_CAM_ORBIT_GLIDE_STOP 2 /* drop the tail once it decays below this (units/frame) */

/* Mouse camera --------------------------------------------------------------*/
#define MOUSE_CAM_DIVISOR_DEFAULT 4   /* pixel-to-angle scaling (lower = faster) */
#define MOUSE_CAM_SMOOTHING_DEFAULT 2 /* BetaCam lerp divisor during orbit (1=snap, higher=laggier) */
#define MOUSE_CAM_DEAD_ZONE 2         /* ignore deltas smaller than this (pixels, pre-scale) */
#define MOUSE_CAM_ZOOM_MULT 1         /* wheel zoom multiplier (applied to FOLLOW_CAM_ZOOM_STEP) */
#define MOUSE_CAM_SENS_DEFAULT 4      /* default sensitivity (1-10 range) */

/* Ground / occlusion clearance (Auto camera only; community) -----------------*/
/* The ground is known everywhere in the section, so the pitch that keeps a view
 * out of it can be worked out rather than waited for: the eye
 * FOLLOW_CAM_ZONE_HEIGHT_FLOOR over the ground under it, and the line to the hero
 * cam_ground_clear over the ground between them. Terrain with a corner less than
 * CLIP_NEAR in front of the eye is not drawn, and a hill that close is a black
 * part of the picture whether or not it hides him. What the ground needs above
 * the player's own pitch goes into the extra cam_obstruct keeps, and eases in and
 * out with it. On by default. cvar cam_ground. */
#define FOLLOW_CAM_GROUND_DEFAULT 1             /* master enable (cam_ground) */
#define FOLLOW_CAM_GROUND_CLEARANCE_DEFAULT 600 /* keep the sight line this far above terrain */
#define FOLLOW_CAM_GROUND_AHEAD_MS 600          /* how far ahead the ground is asked about */
#define FOLLOW_CAM_GROUND_AHEAD_STEP 50         /* and how closely (ms) */
#define FOLLOW_CAM_GROUND_AHEAD_MAX 500         /* further than anything goes on an axis in that time: he was placed there */
#define FOLLOW_CAM_GROUND_LEAD_MS 160           /* how long the extra takes to follow: ten updates at 60 frames a second */
#define FOLLOW_CAM_GROUND_RATE 700              /* pitch units a second it is given to rise by */

/* Obstruction clearance (Auto camera only; community) -------------------------*/
/* The classic camera asks SearchCameraPos, once per recentre, how steeply it has
 * to look down for the boom to clear the terrain, the scenery boxes and the
 * scripted objects between it and the hero, and the answer is written into
 * AlphaCam. The classic camera gives that pitch back at its next off-screen
 * recentre. The Auto camera has no such recentre, so the pitch stays as though
 * the player had set it. On, the Auto camera asks the same question on every
 * update without letting it write anything, and carries what the place needs
 * above its own pitch as an extra that eases up and down and is added for the
 * render only. The recentres' own searches stand down while it has the view
 * outdoors, and so does the hidden-hero recentre for as long as the extra is
 * still on its way up. On by default. cvar cam_obstruct. */
#define FOLLOW_CAM_OBSTRUCT_DEFAULT 1
/* What cam_obstruct's search minds. On, it leaves scenery out: scenery that hides
 * the hero is drawn see-through at any distance (NEARSCENERY.H), so there is
 * nothing to tilt over. The ground and a scene's objects cannot be seen through
 * and tilt the view as before. Without fix_near_scenery nothing is drawn
 * see-through, and scenery counts again. cvar cam_see_past. */
#define FOLLOW_CAM_SEE_PAST_DEFAULT 1
#define FOLLOW_CAM_OBSTRUCT_EASE 10 /* extra-pitch lerp divisor (higher = lazier ease) */
/* The same while the hero is drawn fully hidden (cvar cam_obstruct_hurry). Lower
 * shows him sooner and tilts harder to do it, and 1 is a cut. The default is
 * the ordinary ease, which is no hurry at all: played at 1080p, 3 closed a
 * third of the gap in the one frame he was hidden and read as a pop of ten
 * degrees, and 10 did not show. */
#define FOLLOW_CAM_OBSTRUCT_HURRY_DEFAULT 10
#define FOLLOW_CAM_OBSTRUCT_MIN_STEP 4     /* minimum change per eased frame (AlphaCam units) */
#define FOLLOW_CAM_OBSTRUCT_PITCH_MAX 1000 /* never render steeper than this; 1024 is straight down */
/* Where the search finds nothing and the hero is drawn hidden all the same, the
 * render's word is taken over the search's: the extra is raised by a step for
 * each such frame, and that floor holds until he has walked this far from where
 * it was last raised. The step is taken whole, not eased: it is small enough not
 * to read as a pop, and eased at the ordinary rate it left him hidden for a
 * second at a time by the covered bridge. */
#define FOLLOW_CAM_OBSTRUCT_HIDDEN_STEP 20   /* extra pitch added per frame he is still hidden (AlphaCam units) */
#define FOLLOW_CAM_OBSTRUCT_FLOOR_REACH 2048 /* distance on either axis over which a floor is kept (world units, four bricks) */
/* How far such a climb may go without a frame that shows him, and how steep it
 * may make the view (70 degrees). What the boxes miss is cleared within a few
 * steps or not at all: past that the view only ends up straight above whatever
 * hides him. The view then goes back down, and is not raised again for an ask of
 * the search that has just failed there, until he has walked the same distance
 * on or the camera has turned this far. */
#define FOLLOW_CAM_OBSTRUCT_CLIMB_MAX 160
#define FOLLOW_CAM_OBSTRUCT_CLIMB_PITCH 800
#define FOLLOW_CAM_OBSTRUCT_FAILED_TURN 512 /* 45 degrees */
/* Hidden this long with nothing left for the pitch to do, the camera comes round
 * behind him. */
#define FOLLOW_CAM_OBSTRUCT_LOST_MS 500
#define FOLLOW_CAM_OBSTRUCT_ROOFS_MAX 8 /* boxes over his head that are left out of the search */

/* Gamepad right-stick camera ------------------------------------------------*/
#define GAMEPAD_CAM_SENS_DEFAULT 5 /* default right-stick sensitivity (1-10 range) */
/* Defaults for the runtime GamepadCamMaxBeta / GamepadCamMaxAlpha globals
 * (cvar cam_stick_max_x / cam_stick_max_y, cfg keys of the same name). */
#define GAMEPAD_CAM_BETA_MAX_DEFAULT 36  /* orbit units per frame at full deflection, sens 10 (the ceiling) */
#define GAMEPAD_CAM_ALPHA_MAX_DEFAULT 10 /* elevation units per frame at full deflection, sens 10 (the ceiling) */
