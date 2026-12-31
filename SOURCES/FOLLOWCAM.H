#ifndef FOLLOWCAM_H
#define FOLLOWCAM_H

#include <SYSTEM/ADELINE_TYPES.H>

struct T_SETTING; /* SETTINGS.H; a pointer to a table needs no more */

/* The Auto camera (user-facing name; config key FollowCamera, legacy
 * AutoCameraCenter): the third-person camera that tracks the hero in exterior
 * cubes.  Its per-frame update, the state that update carries between frames,
 * and the settings that tune it live in FOLLOWCAM.CPP; the tunable defaults are
 * in FOLLOWCAM_CFG.H and the angle arithmetic in FOLLOWCAM_MATH.H.
 *
 * This header declares exactly what FOLLOWCAM.CPP defines, so a caller that
 * reaches for Auto-camera state includes this and the dependency is visible in
 * its include list.  The manual camera sources that feed it (mouse drag,
 * gamepad right stick) are EXTFUNC.CPP's, and their globals are still declared
 * in C_EXTERN.H.
 *
 * The main loop drives the camera through the calls below rather than touching
 * the smoothing state directly; that state stays private to the .CPP. */

/* Per-frame update, exterior only. Spring-arm zoom, lazy orbit and pan drift,
 * terrain occlusion clearance, and the manual-override fade. */
extern void UpdateFollowCameraExt(void);

/* A scene change has put the hero in a new outdoor scene and the camera has to
 * be put somewhere. With cam_scene_carry on and the Auto camera holding the
 * view, this aims it behind him at the pitch the player already had, and at his
 * pan too when the scene left was also outdoors (out of an interior the pan
 * goes home), and returns TRUE, and ChangeCube skips its own CameraCenter. In
 * every other case it does nothing and returns FALSE: the setting off, the
 * classic camera, an interior, or a load, whose camera comes from the save
 * file. */
extern S32 FollowCamCarryIntoScene(void);

/* The hero has gone through a zone into another scene and ChangeCube centres
 * the camera there: CameraCenter(0), which leaves its angles alone. Over the
 * seam between two outdoor scenes the picture goes on, so the view on screen
 * goes on with it, as a place in the new scene, and a scripted shot that fires
 * on arrival, or is given back there, blends from it (cam_shot_blend_ms). At
 * every other arrival no blend goes on and none starts. */
extern void FollowCamWalkIntoScene(void);

/* For camtrace: the followed object was just drawn fully hidden, and what was
 * done about it (1 nothing, 2 the clearance raised, 3 the camera sent back
 * behind it: a recentre, or a turn that eases there). The largest value since
 * the last trace line is the one it prints. A blend that runs is told by it
 * too, and rises over the scenery as well as the ground from there on. */
extern void FollowCamNoteHidden(S32 what);

/* cam_obstruct. TRUE while the Auto camera's eased clearance stands in for the
 * classic obstruction search: the setting is on and the Auto camera has the
 * view outdoors. CameraCenter then leaves SearchCameraPos out, so nothing
 * writes a pitch into AlphaCam that the player did not set. */
extern S32 FollowCamObstructOwnsSearch(void);

/* cam_obstruct and cam_ground. The pitch to add to AlphaCam wherever the
 * exterior camera is set from the globals: CameraCenter and the scene render. 0
 * unless one of them is on and the Auto camera has the view outdoors, so those
 * callers are unchanged without them. */
extern S32 FollowCamRenderExtraPitch(void);

/* Set the exterior camera for the frame from the globals: CameraCenter and the
 * scene render call this instead of SetFollowCamera. With cam_shot_blend_ms on
 * and a scripted shot having just taken the view or given it back, it sets the
 * blend between the view before and the one the globals describe; otherwise
 * exactly the globals, with the extra pitch added (FollowCamRenderExtraPitch). */
extern void FollowCamSetView(void);

/* --- A view between the last two simulation steps (gfx_interp, OBJ_INTERP.H) ---
 *
 * The Auto camera moves once a simulation step, and so does the interior follow. With every actor
 * drawn between his last two steps on a frame that has none of its own, the view has to be drawn
 * between its last two as well, or he shakes against the ground.
 *
 * Only the picture gets that view. Outside AffScene the camera, the projection and everything here
 * are what they are with the setting off, whatever the last frame was drawn with, so nothing the
 * game asks of the camera changes. AffScene puts the picture's view in place for as long as it draws
 * (FollowCamSceneBegin, FollowCamSceneEnd): a frame that draws the actors alone draws them through
 * the view the ground under them was drawn with, a message box over a stopped game included. */

/* After each simulation step: note the view it left. `cut` is a step the followed object was put
 * somewhere in, and is not drawn across. */
extern void FollowCamBetweenStep(S32 cut);

/* The view for this frame, num/den of the way between those two. With num equal to den the frame is
 * not between two steps, and the view is the simulation's. `redraw` says the frame draws the ground
 * anyway. Returns whether it has to: with `redraw`, or when the ground on screen was drawn with
 * another view. The followed object is read where the frame draws it. */
extern S32 FollowCamBetweenPlace(U32 num, U32 den, S32 redraw);

/* The frame is drawn: what is drawn next is not placed by the call above. */
extern void FollowCamBetweenDone(void);

/* Forget both views: a scene change, a load, the setting switched on. */
extern void FollowCamBetweenReset(void);

/* The view was put somewhere while the frame was drawn: nothing until the next step is between. */
extern void FollowCamBetweenHold(void);

/* AffGrilleExt's camera: the view FollowCamBetweenPlace chose, or FollowCamSetView. After
 * FollowCamSceneAgain the next one is the view the ground on screen already has. */
extern void FollowCamSetSceneView(void);
extern void FollowCamSceneAgain(void);

/* Around everything AffScene draws, and around a rebuild of the room or the ground behind a menu. */
extern void FollowCamSceneBegin(void);
extern void FollowCamSceneEnd(void);

/* Set the exterior camera back to the view the last scene render showed, with no
 * side effects: for code that borrows the 3D camera mid-frame (a 3D icon) and
 * puts it back. On a frame with no simulation step the terrain is not redrawn,
 * so the actors drawn after it must use the camera that terrain was drawn with,
 * not the globals, which hold a blend's end view. Falls back to the globals and
 * the extra pitch when no Auto-camera view of this scene is live. */
extern void FollowCamApplyShownView(void);

/* cam_shot_blend_ms. A camera zone is about to write its shot into the globals:
 * blend into it from the view on screen, and blend out of it on the next update
 * the Auto camera runs. Called before the zone writes anything. */
extern void FollowCamShotTookView(void);

/* cam_shot_blend_ms. The shot just applied is to be shown whole on the next
 * frame, with no blend into it: a sign's shot, drawn once and then held still
 * under its message. The blend out of it, when the Auto camera or the zone the
 * hero stands in takes the view back, runs as from any shot, over
 * cam_sign_blend_ms when that is set. */
extern void FollowCamShotAtOnce(void);

/* cam_text_glide. The same for a sign's shot that is to be glided into under its
 * message: the blend into it goes on, and the message draws the scene whole for
 * as long as it runs. FALSE, and the shot is shown at once, where none runs. */
extern S32 FollowCamSignGlides(void);

/* cam_text_glide. The view the glide ends on, for what a message has to know of
 * it before it is shown. FollowCamApplyShownView puts back the frame's. */
extern void FollowCamApplyGlobalView(void);

/* cam_text_glide. A message sets the game clock back when it closes. A blend
 * still running then goes on from where it is: take the first before the clock
 * changes and give it to the second after. */
extern S32 FollowCamBlendElapsed(void);
extern void FollowCamBlendGoOnFrom(S32 elapsed);

/* TRUE while a blend runs (cam_shot_blend_ms, cam_center_blend_ms). The scene is
 * redrawn whole on every frame of one, since the view moves whether or not the
 * hero does. */
extern S32 FollowCamBlending(void);

/* cam_see_past. TRUE while the Auto camera looks past scenery that hides the
 * hero, which is then drawn see-through, instead of tilting over it. */
extern S32 FollowCamSeesPast(void);

/* cam_obstruct. A scripted shot has just been applied. It starts as written:
 * the extra and any floor learnt for the view before it are dropped. */
extern void FollowCamObstructShotFired(void);

/* cam_obstruct and cam_ground. A re-aim or an arrival has just placed the camera
 * with a cut. Have the clearance start the next update at what the place needs,
 * instead of easing up to it from wherever the last view left it. */
extern void FollowCamObstructSettle(void);

/* cam_obstruct. The hero has just been drawn fully hidden. TRUE when the eased
 * clearance answers for it, and the caller leaves the classic recentre out: it
 * raises the camera over what is in the way, and where that does not show him
 * lowers it again and turns the camera round behind him. FALSE when it has no
 * say here, and the classic recentre is the answer. */
extern S32 FollowCamObstructHidden(void);

/* cam_obstruct. The hero has just been drawn, and some of him shows. */
extern void FollowCamObstructSeen(void);

/* One line per frame describing where the camera is and who is deciding that
 * (console `camtrace`). Called every frame from the main loop, not from the
 * update above: the update runs only while the Auto camera holds the view, so a
 * trace written from in there could never report a camera zone, a cutscene, an
 * interior or the classic camera. */
extern void FollowCamTrace(void);

/* Re-sync the smoothing state to the camera as it stands, after the view has
 * been recentred from outside (scene reset). Without this the arm length, the
 * rotation target and the extra pitch are all left describing the old position,
 * and the first frame back glides in from it.
 *
 * This also puts the arm back to FOLLOW_CAM_INITIAL_DIST, discarding whatever
 * the player had zoomed to. That is what Center camera is expected to do, but it
 * makes this the wrong call for anything that merely wants the smoothing state
 * re-synced: a cube transition using it would reset every player's zoom on every
 * scene change. */
extern void FollowCamResetToView(void);

/* Center camera, asked for by the player with the Auto camera on: CameraCenter(1),
 * and with `zoom` the re-sync above, which puts his zoom back as well (the key and
 * the pad's button; the mouse's leaves it). With cam_center_blend_ms on, the frame
 * then blends to the new view from the one on screen, from the next update on. At
 * 0, and indoors, it is a cut.
 *
 * In the box of a scripted shot it also releases the shot, where
 * FollowCamCanRelease says so. One that holds the view and is not released keeps
 * it, and the call does nothing. */
extern void FollowCamCenterView(S32 zoom);

/* cam_zone_release. TRUE while the followed object is in the box of a scripted
 * shot that has fired and Center camera would take the view back from it. */
extern S32 FollowCamCanRelease(void);

/* cam_zone_release. Whether the camera zone with these Info7 flags is one Center
 * camera took the view back from: it is passed over until he leaves its box, or a
 * script arms it again. FALSE with the setting off, and wherever the Auto camera
 * does not have the view outdoors. */
extern S32 FollowCamShotReleased(S32 flags);

/* Adopt the current BetaCam as the rotation target, for a caller that has just
 * set BetaCam itself (the quarter-turn camera key). Skipping this leaves the
 * lerp pulling back toward the pre-turn angle.
 *
 * Not to be confused with EXTFUNC's FollowCamAdoptAngle(), which solves the
 * other way round: it writes AddBetaCam so the pan offset matches where the
 * camera already is. This one writes the target the lerp is heading for. */
extern void FollowCamSyncTarget(void);

/* How far BetaCam still is from the target of the last update, signed, the short
 * way round: 0 once the lerp has landed. */
extern S32 FollowCamOrbitLag(void);

/* For cam_world_anchor: AddBetaCam has just been solved against the hero's
 * facing as it is now (EXTFUNC's FollowCamAdoptAngle), so the hero's turn since
 * the last update is already in it and is not to be taken out again. */
extern void FollowCamWorldAnchorRebase(void);

/* A scripted shot's loan (cam_zone_return, on by default; cam_zone_anchor, off).
 *
 * A camera zone takes the yaw and the pitch from whoever had them. With either
 * setting on, the Auto camera remembers what it had so the update can give it
 * back when the hero leaves the shot's box, and holds the shot's own yaw while
 * he is inside it. With both off none of these does anything, and the shot's
 * leftovers stay with the camera as they always have.
 *
 * FollowCamLendToShot is called by the zone before it writes its angles, since
 * what has to be remembered is what they are about to replace. */
extern void FollowCamLendToShot(S32 shotBeta);
/* cam_zone_height: the shot's look-at point, as it is applied, so the Auto camera
 * knows how far above the ground the shot was aimed. */
extern void FollowCamNoteShotAim(S32 lookX, S32 lookY, S32 lookZ);

/* The player set that axis by hand, so it is theirs now and is not given back.
 * For the pitch, call it after the tilt has been applied and clamped: the value
 * AlphaCam holds then is remembered as the camera's own. */
extern void FollowCamPlayerTook(S32 yaw, S32 pitch);

/* The pitch the Auto camera rests at when nobody else has it. A recentre tells
 * it the preset it has just set, before the obstruction search can replace it.
 * A shot's loan is taken out against this and returned to it, in place of
 * whatever AlphaCam held when the shot fired, and the Auto camera starts from
 * it when it takes the view over from the classic one or after a load. */
extern void FollowCamNoteOwnPitch(S32 alpha);

/* The same after a load, once the scene, its zones and the view are the file's.
 * A save holds the pitch that was on screen and not who set it: it is taken for
 * the player's tilt unless it is a shot's or the obstruction search's. */
extern void FollowCamNoteLoadedPitch(void);

/* That pitch, or -1 while none is known. For a caller whose recentre is the
 * engine's doing and not the player's, to put back what CameraCenter noted. */
extern S32 FollowCamOwnPitch(void);

/* Nothing is owed any more: a recentre, a scene change that recentres, a
 * cutscene, a loaded save or the Auto camera being switched off decided where
 * the camera points. Walking through a door does not: the pan and the pitch
 * survive a visit to an interior, so the loan does too. */
extern void FollowCamForgetLoan(void);

/* Told once per simulated frame whether the scene is an exterior, so the loan
 * can see the frame the hero comes out of an interior. Called from the main
 * loop after that frame's zone check, because the zone over a door fires as he
 * arrives and what it lends has to be on the books before this looks at them. */
extern void FollowCamNoteScene(S32 exterior);

/* Once a frame, beside FollowCamNoteScene: whether a cutscene has the camera.
 * A shot that fires as one ends owes back "behind the hero" for the yaw, not
 * the pan the cutscene's own shots left. */
extern void FollowCamNoteCinema(S32 cinema);

/* Once a simulation step, before the update, whether or not the update then
 * runs. The eases paced by the clock (cam_ease_ms, cam_target_ms) take the time since the
 * previous update for a step's length, and this is how the update knows that
 * the previous one was on the step before: a camera zone, a cutscene or a
 * building in between and the time is not a step's, and is not spent. Called
 * once per simulation step, so a rendered frame that skips the simulation (above
 * ~60 fps with the fixed step on) is no gap. */
extern void FollowCamNoteFrame(void);

/* --- The interior (isometric) view's sub-tile position ---------------------
 *
 * An interior's camera USED to be a tile (`StartXCube` * SIZE_BRICK_XZ) and nothing else, so following
 * the hero there meant a 24-pixel cut every time he crossed a brick. The eye is free to sit anywhere,
 * though -- the projection is a linear function of the camera position, so an offset is a shift of
 * the picture -- and the calls below follow where he actually is. That offset is applied as a shift in
 * WHOLE PIXELS of the projection centre (`FollowCamIsoCentre`), with the camera itself left on the
 * tile's corner, and GRILLE.CPP's brick lattice reads the same shift (`FollowCamIsoPan`), so the grid,
 * the objects and the sprites all slide together and none of them rounds differently from another.
 *
 * The tile keeps its own job: it is the render's anchor, what the brick window is walked from. It is
 * not the eye's target, which is what makes the motion continuous instead of one brick at a time.
 *
 * It moves the view and nothing in the world: no actor, no random draw. It does move the tile
 * `Start*Cube`, as the classic camera's recentre always has from the same place in the main loop, and
 * a savegame stores the tile, so a save made with it on can open a room on a different tile. The
 * world hash of a recording is the same with it on and off. */

/* Whether the interior follow places the view this frame: on, in an interior, and neither a camera
 * zone nor the labyrinth mode has the view. The tile step (PERSO.CPP) and the pan ask the same thing,
 * or the tile would step a brick at a time where no pan smooths it. */
extern S32 FollowCamIsoOwned(void);

/* Place the camera on the hero. Called once per frame from the main loop, immediately before the
 * frame is drawn: the tick has just moved him, and this is what the frame shows -- one frame's walk
 * of a pan, not a brick's worth of catch-up. It does not ease toward him: he walks 7 to 23 units a
 * frame and a pixel of iso picture is 17 to 21 of them, so a step that is a fraction of his is a
 * frame that does not move the picture at all, and an eye that eases never closes the rest: it draws
 * him up to a pixel off centre for the whole of a walk and then slides the room that pixel when he
 * stops (FOLLOWCAM.CPP). Returns TRUE while the view moved, which is also the frames the scene must
 * be fully redrawn on. */
extern S32 FollowCamIsoGlide(void);

/* Settle where the view is this frame (the eye as the glide last left it, or the hero's tile when the
 * follow is off or the view is somebody else's) and put the projection centre on it. Called by
 * CameraCenter (INTEXT.CPP), which then places the camera on the tile's corner as it always has. */
extern void FollowCamIsoPlaceView(void);

/* Set the isometric projection centre: `base` (Init3DView's framebuffer centre) plus the pan already on
 * screen. Init3DView goes through this, so every menu that restores the 3D view keeps the pan. It moves
 * the pan only when the tile has moved since, which is a new picture the bricks are redrawn for. */
extern void FollowCamIsoCentre(S32 baseX, S32 baseY);

/* AffScene is about to redraw the bricks: bring the pan to the view's, so the room and the objects drawn
 * over it agree. With the main loop's glide and a new tile, the only times the pan changes. */
extern void FollowCamIsoBricksRedrawn(void);

/* The pixel shift the projection centre carries now (FOLLOWCAM_MATH.H's `FollowCamIsoPan*` of the
 * eye's offset, as last applied). The brick lattice adds it. Zero whenever the eye is on its tile --
 * which is every interior frame with the option off -- and outside interiors. */
extern void FollowCamIsoPan(S32 *x, S32 *y);

/* Drop the eye onto the hero: the view has just been placed deliberately (a scene load, the centre
 * key, a scripted camera), and a pan out of where it used to be is a cut that something meant to
 * make. */
extern void FollowCamIsoGlideReset(void);

/* cam_interior_look. The right stick picks the corner the interior follow looks toward. Called
 * once per simulation step from the main loop, where the player may move the camera: not under a camera
 * zone's shot nor in a cutscene. */
extern void FollowCamIsoStick(void);

/* The centre key with the view toward a corner: he goes back to the middle, over the follow's glide.
 * Returns FALSE, having done nothing, where the key has only its own recentre to do. */
extern S32 FollowCamIsoToMiddle(void);

/* Whether the right stick is the interior follow's in this scene, so JOYSTICK.CPP does not send its
 * bindings as well. By the scene and not by who has the view: a binding that came and went with every
 * camera zone would be worse than none. */
extern S32 FollowCamIsoTakesStick(void);

/* A camera zone is about to put a new shot on the interior view (OBJECT.CPP's SetZoneCamera): with
 * the interior follow on, the view glides into it from what is on screen over cam_shot_blend_ms,
 * whether the view was the follow's or another zone's. Does nothing with the follow off. */
extern void FollowCamIsoShotTookView(void);

/* Set by CheckZoneSce on each frame the followed object stands in the box of a
 * camera zone that has fired, and cleared with CameraZone at the top of the
 * frame. CameraZone itself cannot say this: for a zone that fires once it is
 * true for a single frame, however long the hero stays in the box. */
extern S32 FollowCamInShotBox;

/* Set by CheckZoneSce on a frame the followed object is in no camera zone's box
 * but within FOLLOW_CAM_SHOT_REACH under or over that of one that holds the view
 * (ZONE_OBLIGATOIRE), and cleared with CameraZone at the top of the frame. */
extern S32 FollowCamNearShotBox;

/* From CheckZoneSce, on each frame such a zone has the view, with the object in
 * its box. It is the shot that stays on screen while FollowCamNearShotBox is set
 * and the object is within FOLLOW_CAM_SHOT_GAP of there, until the player moves
 * the camera or anything else asks for the view. */
extern void FollowCamNoteHeldShot(void);

/* The mouse and the right stick turn the camera left and right the other way. Up and down are
 * MouseCameraInvertY and GamepadCameraInvertY, C_EXTERN.H. */
extern S32 MouseCameraInvertX;
extern S32 GamepadCameraInvertX;

/* Settings. Read from the cfg by ReadConfigFile and written back by
 * WriteConfigFile (both PERSO.CPP); most are also console cvars. Defaults in
 * FOLLOWCAM_CFG.H. */
extern S32 FollowCamera;                  /* the Auto camera is on (config key FollowCamera) */
extern S32 FollowCamInterior;             /* the interior view follows the hero (config key
                                           * FollowCameraInterior) -- see FOLLOWCAM_CFG.H */
extern S32 FollowCamInteriorLook;         /* where it looks: FOLLOW_CAM_LOOK_* (cvar cam_interior_look) */
extern S32 FollowCamReengageFrames;       /* frames before auto-cam re-centers after a manual pan */
extern S32 FollowCamDriftDivisor;         /* auto-cam re-center drift divisor (higher = gentler) */
extern S32 FollowCamSceneCarry;           /* start behind the hero in a new outdoor scene, pitch kept (cvar cam_scene_carry) */
extern S32 FollowCamZoneSkip;             /* leave latching camera zones unfired while the player steers (cvar cam_zone_skip) */
extern S32 FollowCamObstruct;             /* eased obstruction clearance in place of the classic search (cvar cam_obstruct) */
extern S32 FollowCamSeePast;              /* scenery hiding the hero is seen through, not tilted over (cvar cam_see_past) */
extern S32 FollowCamObstructHurryDivisor; /* cam_obstruct: ease divisor while the hero is hidden (cvar cam_obstruct_hurry) */
extern S32 FollowCamGround;               /* tilt up to keep the view out of the ground (cvar cam_ground) */
extern S32 FollowCamGroundClearance;      /* cam_ground: how far over the ground the line to the hero stays (cvar cam_ground_clear) */
extern S32 FollowCamManualHoldFrames;     /* manual-override hold length (cvar cam_manual_hold) */
extern S32 FollowCamHoldAngle;            /* hold manual rotation, no auto-recenter drift (cvar cam_hold_angle) */
extern S32 FollowCamPitchZoom;            /* the arm shortens as the camera is tilted toward the ground (cvar cam_pitch_zoom) */
extern S32 FollowCamZoneReturn;           /* give a shot's yaw and pitch back on leaving its box (cvar cam_zone_return) */
extern S32 FollowCamZoneAnchor;           /* hold a latching shot's world yaw while inside its box (cvar cam_zone_anchor) */
extern S32 FollowCamZoneHeight;           /* keep a lent shot's eye height: aim above the hero, floor under the eye (cvar cam_zone_height) */
extern S32 FollowCamZoneRelease;          /* Center camera takes the view back from a shot until he leaves its box (cvar cam_zone_release) */
extern S32 FollowCamWorldAnchor;          /* hold the camera's world yaw while the hero turns (cvar cam_world_anchor) */
extern S32 FollowCamWorldReturn;          /* cam_world_anchor with cam_hold_angle 0: units walked that pace the return behind the hero (cvar cam_world_return) */
extern S32 FollowCamWorldLeash;           /* in its place: turn toward where he is heading, % of a leash as long as the arm; 0 = off (cvar cam_world_leash) */
extern S32 FollowCamEaseMs;               /* time constant of the yaw's ease behind the hero, ms; 0 = per-frame lerp (cvar cam_ease_ms) */
extern S32 FollowCamTargetMs;             /* time constant of the look-at point's ease, ms; 0 = pinned to the hero (cvar cam_target_ms) */
extern S32 FollowCamShotBlendMs;          /* blend into and out of a scripted shot, ms; 0 = cut (cvar cam_shot_blend_ms) */
extern S32 FollowCamTextGlide;            /* glide into a sign's shot under its message, 0 = cut (cvar cam_text_glide) */
extern S32 FollowCamSignBlendMs;          /* blend back from a sign's shot, ms; 0 = as cam_shot_blend_ms (cvar cam_sign_blend_ms) */
extern S32 FollowCamCenterBlendMs;        /* blend behind the hero on Center camera, ms; 0 = cut (cvar cam_center_blend_ms) */

/* Live state other TUs read or write. The rest of the smoothing state is
 * private to FOLLOWCAM.CPP. */
extern S32 FollowCamBaseDist;      /* player's chosen zoom distance (0 = uninitialised) */
extern S32 FollowCamReengageDelay; /* frames before auto-center resumes after manual pan */
extern S32 FollowCamManualHold;    /* frames until cam_ground's margin is whole again after a manual nudge */

/* Console `camtrace`: log the Auto-camera angle state each frame. */
extern S32 DbgCamTrace;

/* The cfg keys this module owns: read them into the settings above, clamped, and
 * write them back. CONFIG_FILE.CPP calls these instead of naming the keys
 * itself, so a setting added here needs no edit there and its clamp cannot end
 * up in a different file from the arithmetic that requires it.
 *
 * Not the whole set: the `FollowCamera` master toggle keeps its own position in
 * the file, because these run as one contiguous block and moving it would
 * reorder every player's lba2.cfg on the next write. */
extern void FollowCam_ReadConfig(void);
extern void FollowCam_WriteConfig(void);

/* The table itself, for what walks every setting: the recording header. */
extern const T_SETTING *FollowCam_Settings(S32 *count);

/* The console cvars and commands this module owns, registered from
 * Console_RegisterAll. Same reason as the cfg pair: a setting added here is
 * added in one file, and the console does not need to know the name of a camera
 * variable to expose it. */
extern void FollowCam_RegisterCvars(void);
extern void FollowCam_RegisterCommands(void);

/* The i-th of the values the Auto camera keeps between frames that a savegame does not hold
 * and a load does not set, or NULL past the last. The first frame after a load is eased from
 * them, so a session recording carries them (CONTROL.CPP, `state.camera`). */
extern S32 *FollowCam_UnsavedState(S32 i);

#endif /* FOLLOWCAM_H */
