#include "C_EXTERN.H"

#include "CONSOLE/CONSOLE.H" /* Console_RegisterCvar, for this module's own cvars */
#include "NEARSCENERY.H"
#include "FOLLOWCAM.H"
#include "FOLLOWCAM_CFG.H"
#include "FOLLOWCAM_MATH.H"
#include "INTEXT.H" /* SetIsoCamera: placing the isometric eye, water clip and all */
#include "SETTINGS.H"
#include <3D/RENDERINTERP.H> /* the view between two steps */
#include "INPUT.H"
#include "JOYSTICK.H" /* the right stick, which picks the interior follow's corner */
#include <SYSTEM/KEYBOARD_KEYS.H>
#include <SYSTEM/MOUSE.H>
#include <SYSTEM/DEFFILE.H>
#include <SYSTEM/LOG.H>
#include <math.h>

/* FollowCamera refreshes terrain with AFF_ALL_FLIP every movement frame.
 * AFF_ALL_FLIP runs the full AffScene preamble (MemoClipWindow / UnsetClipWindow
 * / ClearImpactRain) before the render, preventing black edges from active clip
 * regions. Wall-clock time during the render+vsync wait is correctly credited
 * to TimerRefHR by ManageTime() after the LIB386/SYSTEM/TIMER.CPP generalised
 * fix; see docs/TIMING.md. Vsync naturally caps terrain refreshes at the
 * display rate (~60 Hz). When the hero is idle, all work is skipped entirely. */
/* Settings, read from the cfg and mostly exposed as console cvars. Defaults in
 * FOLLOWCAM_CFG.H. Declared in FOLLOWCAM.H. */
S32 FollowCamera = FALSE;
S32 MouseCameraInvertX = FALSE;
S32 GamepadCameraInvertX = FALSE;
S32 FollowCamInterior = FOLLOW_CAM_INTERIOR_DEFAULT;
S32 FollowCamInteriorLook = FOLLOW_CAM_INTERIOR_LOOK_DEFAULT;
S32 FollowCamReengageFrames = FOLLOW_CAM_REENGAGE_FRAMES_DEFAULT;
S32 FollowCamDriftDivisor = FOLLOW_CAM_DRIFT_DIVISOR_DEFAULT;
S32 FollowCamSceneCarry = FOLLOW_CAM_SCENE_CARRY_DEFAULT;
S32 FollowCamZoneSkip = FOLLOW_CAM_ZONE_SKIP_DEFAULT;
S32 FollowCamObstruct = FOLLOW_CAM_OBSTRUCT_DEFAULT;
S32 FollowCamSeePast = FOLLOW_CAM_SEE_PAST_DEFAULT;
S32 FollowCamObstructHurryDivisor = FOLLOW_CAM_OBSTRUCT_HURRY_DEFAULT;
S32 FollowCamGround = FOLLOW_CAM_GROUND_DEFAULT;
S32 FollowCamGroundClearance = FOLLOW_CAM_GROUND_CLEARANCE_DEFAULT;
S32 FollowCamManualHoldFrames = FOLLOW_CAM_MANUAL_HOLD_DEFAULT;
S32 FollowCamHoldAngle = FOLLOW_CAM_HOLD_ANGLE_DEFAULT;
S32 FollowCamPitchZoom = FOLLOW_CAM_PITCH_ZOOM_DEFAULT;
S32 FollowCamZoneReturn = FOLLOW_CAM_ZONE_RETURN_DEFAULT;
S32 FollowCamZoneAnchor = FOLLOW_CAM_ZONE_ANCHOR_DEFAULT;
S32 FollowCamZoneHeight = FOLLOW_CAM_ZONE_HEIGHT_DEFAULT;
S32 FollowCamZoneRelease = FOLLOW_CAM_ZONE_RELEASE_DEFAULT;
S32 FollowCamWorldAnchor = FOLLOW_CAM_WORLD_ANCHOR_DEFAULT;
S32 FollowCamWorldReturn = FOLLOW_CAM_WORLD_RETURN_DEFAULT;
S32 FollowCamWorldLeash = FOLLOW_CAM_WORLD_LEASH_DEFAULT;
S32 FollowCamEaseMs = FOLLOW_CAM_EASE_MS_DEFAULT;
S32 FollowCamTargetMs = FOLLOW_CAM_TARGET_MS_DEFAULT;
S32 FollowCamShotBlendMs = FOLLOW_CAM_SHOT_BLEND_MS_DEFAULT;
S32 FollowCamTextGlide = FOLLOW_CAM_TEXT_GLIDE_DEFAULT;
S32 FollowCamSignBlendMs = FOLLOW_CAM_SIGN_BLEND_MS_DEFAULT;
S32 FollowCamCenterBlendMs = FOLLOW_CAM_CENTER_BLEND_MS_DEFAULT;

/* Console `camtrace`. */
S32 DbgCamTrace = 0;

/* Live state. The public half is declared in FOLLOWCAM.H; everything below the
 * blank line is private to this file and reached only through the entry
 * points that header declares. */
S32 FollowCamBaseDist = 0; /* player's chosen zoom distance (0 = uninitialised) */

static S32 FollowCamPrevHeroX = 0;
static S32 FollowCamPrevHeroY = 0;
static S32 FollowCamPrevHeroZ = 0;
static S32 FollowCamPrevHeroBeta = 0;
static S32 FollowCamPrevAddBeta = 0;      /* dirty check: last seen AddBetaCam */
static S32 FollowCamEffectiveDist = 0;    /* spring arm: smoothed distance (0 = uninitialised) */
static S32 FollowCamArmPitched = FALSE;   /* cam_pitch_zoom: the arm is not at the player's zoom, or not back there yet */
static S32 FollowCamArmCarry = 0;         /* cam_pitch_zoom: thousandths of a unit the arm's ease has earned and not yet moved */
static S32 FollowCamTargetBeta = 0;       /* rotation lag: desired BetaCam */
S32 FollowCamReengageDelay = 0;           /* frames before auto-center resumes after manual pan */
S32 FollowCamManualHold = 0;              /* frames until cam_ground's margin is whole again after a manual nudge */
static S32 FollowCamPrevBaseDist = -1;    /* dirty: zoom from GereExtKeys (numpad * /) */
static S32 FollowCamPrevAlphaCam = -1;    /* dirty: numpad +/- elevation while follow */
static S32 FollowCamObstructExtra = 0;    /* obstruction and ground clearance: eased pitch added for the render */
static S32 FollowCamObstructTarget = 0;   /* obstruction clearance: what the last probe asked for */
static S32 FollowCamObstructSnap = 0;     /* obstruction clearance: the next update starts settled */
static S32 FollowCamObstructHurrying = 0; /* obstruction clearance: the hero was drawn hidden (1 while rising, 2 with the search silent) */
static S32 FollowCamObstructFloor = 0;    /* obstruction clearance: the least extra a hidden hero has shown this spot to need */
static S32 FollowCamObstructFloorX = 0;   /* obstruction clearance: where he stood when the floor was last raised, or given up */
static S32 FollowCamObstructFloorZ = 0;
static S32 FollowCamObstructAsk = 0;     /* obstruction clearance: what the search asked for at the last update */
static S32 FollowCamObstructClimb = 0;   /* obstruction clearance: how far the floor has been raised since he was last seen */
static S32 FollowCamObstructFailed = -1; /* obstruction clearance: the search's ask that did not show him at this spot (-1 none) */
static S32 FollowCamObstructFailedBeta = 0;
static S32 FollowCamLost = FALSE;       /* hidden hero: he was hidden when last drawn */
static U32 FollowCamLostSince = 0;      /* hidden hero: TimerRefHR when he went out of sight */
static U32 FollowCamLostLast = 0;       /* hidden hero: TimerRefHR when he was last drawn hidden */
static S32 FollowCamLostTurned = FALSE; /* hidden hero: the camera has been sent round behind him since */
static S32 FollowCamHiddenSeen = 0;     /* camtrace: what the last render made of a hidden hero (FollowCamNoteHidden) */
/* Where the isometric eye is, in world units: the hero's own position, where `FollowCamIsoGlide`
 * puts it every frame, or the tile's corner when the follow is off. Absolute rather than
 * an offset because the tile below it steps -- the follow's own step, a script, a scene load -- and
 * "how far from the tile" is then one subtraction, which is what the trace and the lattice's pan
 * both read. Set to FALSE, the next placement derives it afresh. */
static S32 FollowCamIsoViewX = 0;
static S32 FollowCamIsoViewY = 0;
static S32 FollowCamIsoViewZ = 0;
static S32 FollowCamIsoViewSet = FALSE;
/* The pixel shift the iso projection centre carries now (`FollowCamIsoCentre`), and the centre it is
 * added to. The lattice reads the same pair, so bricks and projected points cannot disagree. */
static S32 FollowCamIsoPanAppliedX = 0;
static S32 FollowCamIsoPanAppliedY = 0;
static S32 FollowCamIsoCentreX = 0;
static S32 FollowCamIsoCentreY = 0;
/* The tile the applied pan was measured from: the pan is an offset from it, so a new tile is a new
 * picture, and the bricks are redrawn for it anyway. */
static S32 FollowCamIsoPanTileX = -1;
static S32 FollowCamIsoPanTileY = -1;
static S32 FollowCamIsoPanTileZ = -1;
/* The eye the applied pan was measured from (the view as shown), and the blend that carries the
 * picture from one owner's view to the other's when a camera zone or a scripted shot takes the
 * interior view or gives it back (cam_shot_blend_ms, the setting the exterior blend uses). */
static S32 FollowCamIsoShownX = 0;
static S32 FollowCamIsoShownY = 0;
static S32 FollowCamIsoShownZ = 0;
static S32 FollowCamIsoShownAtX = 0; /* and where on the picture that eye is, off the middle (FollowCamLookShareX) */
static S32 FollowCamIsoShownAtY = 0;
static S32 FollowCamIsoShownSet = FALSE;
static S32 FollowCamIsoShownCube = -1;
static S32 FollowCamIsoWasOwned = FALSE;
static S32 FollowCamIsoWasLook = FOLLOW_CAM_LOOK_MIDDLE; /* where it looked and the object the last placement was for */
static S32 FollowCamIsoCouldLook = FALSE;                /* and whether the player had it then (iso_view_can_look) */
static S32 FollowCamIsoWasObj = NUM_PERSO;
static S32 FollowCamIsoStickCorner = 0;       /* the corner the right stick has been pushed to, until it is let go */
static S32 FollowCamIsoOwnerFresh = TRUE;     /* after a cut: the next owner is noted, not blended into */
static S32 FollowCamIsoDrawnSinceCut = FALSE; /* a frame has been drawn since the last cut */
static S32 FollowCamIsoBlendOn = FALSE;
static S32 FollowCamIsoBlendFromX = 0;
static S32 FollowCamIsoBlendFromY = 0;
static S32 FollowCamIsoBlendFromZ = 0;
static S32 FollowCamIsoBlendFromAtX = 0;
static S32 FollowCamIsoBlendFromAtY = 0;
static U32 FollowCamIsoBlendStart = 0; /* TimerRefHR */
static S32 FollowCamIsoBlendDur = 0;
static S32 FollowCamIsoBlendDurPending = FALSE; /* its length is set from the distance, once known */
static S32 iso_blend_left(void);
static void iso_view_blend_from_shown(S32 ms);

/* The eases paced by the clock (cam_ease_ms, cam_target_ms). They are paced by
 * the game clock's time since the previous update, which is a frame's length
 * only when that update ran on the previous frame. */
static U32 FollowCamFrame = 0;             /* simulation steps, counted by FollowCamNoteFrame */
static U32 FollowCamEaseFrame = 0;         /* the frame the last update ran on */
static U32 FollowCamEaseClock = 0;         /* TimerRefHR at the last update */
static S32 FollowCamEaseClockRuns = FALSE; /* those two describe an update the next one can be timed from */
static S32 FollowCamEaseDt = 0;            /* camtrace: the milliseconds this frame's update was paced by */
static S32 FollowCamYawCarry = 0;          /* thousandths of a unit the yaw ease has earned and not yet moved */
static S32 FollowCamTargetLagX = 0;        /* look-at point: how far it trails the spot ahead of the hero, in thousandths of a unit */
static S32 FollowCamTargetLagY = 0;
static S32 FollowCamTargetLagZ = 0;
static S32 FollowCamTargetSpotX = 0; /* look-at point: where that spot was at the last update */
static S32 FollowCamTargetSpotY = 0;
static S32 FollowCamTargetSpotZ = 0;
static S32 FollowCamTargetKnown = FALSE; /* look-at point: the three above are set */

/* The shot of a zone that holds the view, which stays on screen where the hero is
 * just under or over its box (FOLLOW_CAM_SHOT_REACH). What is kept is from the last
 * frame he was in it. */
S32 FollowCamNearShotBox = FALSE;  /* this frame: the followed object is that close to the box of one */
static S32 FollowCamHeldCube = -1; /* the scene, or -1 once anything else has asked for the view */
static S32 FollowCamHeldObj = -1;  /* the followed object, and where it was */
static S32 FollowCamHeldX = 0;
static S32 FollowCamHeldZ = 0;
static S32 FollowCamHeldDist = 0; /* FollowCamBaseDist, which a zoom changes */

/* A scripted shot's loan (cam_zone_return / cam_zone_anchor). The bits say what
 * is still owed: an axis drops out when it has been given back, or when the
 * player sets it by hand and so makes it theirs. RETURNING is set from the frame
 * the hero leaves the shot's box until both axes are settled. */
#define FOLLOW_CAM_LOAN_YAW 1
#define FOLLOW_CAM_LOAN_PITCH 2
#define FOLLOW_CAM_LOAN_RETURNING 4
S32 FollowCamInShotBox = FALSE;         /* this frame: the followed object is in the box of a camera zone that has fired */
static S32 FollowCamLoan = 0;           /* FOLLOW_CAM_LOAN_* */
static S32 FollowCamLentPan = 0;        /* AddBetaCam as it was before the shot */
static S32 FollowCamLentHeroBeta = 0;   /* the hero's facing that pan is measured from (cam_world_anchor) */
static S32 FollowCamLentAlpha = 0;      /* AlphaCam as it was before the shot */
static S32 FollowCamShotBeta = 0;       /* the shot's authored world yaw */
static S32 FollowCamWasIndoors = FALSE; /* the last simulated frame was in an interior */
static S32 FollowCamWasCinema = FALSE;  /* the last simulated frame was in a cutscene */

/* The view the frame last showed (FollowCamSetView), and the blend from it that a
 * shot taking the view, or giving it back, starts (cam_shot_blend_ms, or for a
 * sign's cam_sign_blend_ms), or Center camera (cam_center_blend_ms). */
typedef struct {
    S32 X, Y, Z; /* look-at point */
    S32 Alpha, Beta, Gamma;
    S32 Dist;
} T_FOLLOW_CAM_VIEW;
static T_FOLLOW_CAM_VIEW FollowCamShown;
static S32 FollowCamShownCube = -1;
static S32 FollowCamShownIsland = -1; /* and where that scene lies: its island, and its square on the island's map */
static S32 FollowCamShownMapX = 0;
static S32 FollowCamShownMapY = 0;
static S32 FollowCamShownLive = FALSE;   /* FollowCamShown is the Auto camera's, outdoors, with nothing else having had the view since */
static S32 FollowCamCutThisStep = FALSE; /* the view was put somewhere with a cut in this simulation step */
static S32 FollowCamShotHadView = FALSE; /* a shot was applied and the update has not run since */
static U32 FollowCamSignUntil = 0;       /* up to this FollowCamFrame the view given back is a sign's */
static S32 FollowCamCentered = 0;        /* how long a blend Center camera is to have, ms, and the update has not run since; 0 = none */
static U32 FollowCamCenteredFrame = 0;   /* FollowCamFrame when Center camera was last asked for */
static T_FOLLOW_CAM_VIEW FollowCamBlendFrom;
static S32 FollowCamBlendTurned = 0; /* the yaw from there to the camera's own, on the side the blend goes round */
static S32 FollowCamBlendOn = FALSE;
static U32 FollowCamBlendStart = 0; /* TimerRefHR */
static S32 FollowCamBlendDur = 0;
static S32 FollowCamBlendHold = 0;        /* how much of it the view it starts from is held for, ms */
static S32 FollowCamCenterHold = 0;       /* the same, of the blend Center camera is to have (FollowCamCentered) */
static S32 FollowCamBlendRise = 0;        /* cam_obstruct: pitch the blend adds in its middle, for him to stay in sight */
static S32 FollowCamBlendRiseSet = FALSE; /* it has been worked out since the blend started */
static U32 FollowCamBlendRiseTime = 0;    /* TimerRefHR when it last was */
static S32 FollowCamBlendRiseCarry = 0;
static S32 FollowCamBlendLost = FALSE; /* he has been drawn hidden since the blend started */

/* gfx_interp: the view after the step before the last, after the last one, and the one the ground on
 * screen is drawn with while that is not FollowCamShown. */
static T_FOLLOW_CAM_VIEW FollowCamStepPrev;
static T_FOLLOW_CAM_VIEW FollowCamStepCur;
static S32 FollowCamStepKnown = FALSE; /* FollowCamStepCur is a view a frame showed */
static S32 FollowCamStepMoved = FALSE; /* the two are one movement of the camera, not a cut */
static T_FOLLOW_CAM_VIEW FollowCamSceneView;
static S32 FollowCamSceneApart = FALSE;
static S32 FollowCamScenePlaced = FALSE; /* this frame is drawn with FollowCamSceneView, indoors with the pan below */
static S32 FollowCamSceneDepth = 0;      /* inside FollowCamSceneBegin */
static S32 FollowCamIsoApartX = 0;       /* the pan the bricks on screen are drawn with, less FollowCamIsoPanApplied* */
static S32 FollowCamIsoApartY = 0;
static S32 FollowCamIsoPlacedX = 0; /* the same for the frame being drawn */
static S32 FollowCamIsoPlacedY = 0;

/* The pitch the Auto camera rests at when nobody else has it: the player's own
 * tilt if they set one, the preset a recentre put there if not. -1 until one of
 * those has happened. AlphaCam cannot stand in for it, because two writers put
 * pitches there that are not the camera's own and nothing takes them away
 * again: a camera zone, and the obstruction search CameraCenter runs, whose
 * position is discarded by the next follow update while the pitch it wrote
 * beside it stays. */
static S32 FollowCamOwnAlpha = -1;

/* The classic camera or a load had the view last, so the next update starts from
 * the camera's own pitch: AlphaCam may hold one of the two above. Not among the
 * values a recording carries (FollowCamUnsaved): a recording and its replay both
 * begin with a load. */
static S32 FollowCamTakesOver = TRUE;

/* cam_world_anchor: the hero's facing AddBetaCam was last measured from. */
static S32 FollowCamAnchorHeroBeta = 0;
static S32 FollowCamWorldReturnCarry = 0; /* thousandths of a unit the return, or the leash, has earned and not yet moved */

/* Whether a blend may be shown at all: the Auto camera has
 * the view outdoors. A cutscene sets the camera it means, and so does the
 * classic camera. */
static S32 FollowCamBlendApplies(void) {
    return FollowCamera AND CubeMode == CUBE_EXTERIEUR AND !CinemaMode;
}

void FollowCamNoteHeldShot(void) {
    if (!FollowCamera OR CubeMode != CUBE_EXTERIEUR)
        return;

    /* The zoom keys step from this, and in a scene that opens under a shot no
     * update has set it yet. */
    if (FollowCamBaseDist == 0)
        FollowCamBaseDist = FOLLOW_CAM_INITIAL_DIST;

    FollowCamHeldCube = NumCube;
    FollowCamHeldObj = NumObjFollow;
    FollowCamHeldX = ListObjet[NumObjFollow].Obj.X;
    FollowCamHeldZ = ListObjet[NumObjFollow].Obj.Z;
    FollowCamHeldDist = FollowCamBaseDist;
}

/* TRUE on a frame the shot on screen stays there with the hero out of its box: he
 * is just under or over it, or the next one, not far from where he left it, and
 * nobody has asked for the view since (FOLLOW_CAM_SHOT_REACH). */
static S32 FollowCamShotStays(void) {
    T_OBJ_3D *ptr3d = &ListObjet[NumObjFollow].Obj;

    if (!FollowCamNearShotBox OR FollowCamHeldCube != NumCube OR FollowCamHeldObj != NumObjFollow OR FollowCamHeldDist != FollowCamBaseDist)
        return FALSE;

    return Distance2D(FollowCamHeldX, FollowCamHeldZ, ptr3d->X, ptr3d->Z) <= FOLLOW_CAM_SHOT_GAP;
}

/* cam_zone_height. How far above the ground under its look-at the last shot
 * was aimed, and what the frame adds to the Auto camera's view for it now: a
 * raised look-at point and a raised pitch, each eased toward what is wanted. */
static S32 FollowCamShotAimLift = 0;
static S32 FollowCamHeightLift = 0;
static S32 FollowCamHeightPitch = 0;
static U32 FollowCamHeightTime = 0;
static S32 FollowCamHeightLiftCarry = 0; /* FollowCamEaseStepMs: thousandths not yet moved */
static S32 FollowCamHeightPitchCarry = 0;

/* The lift, the pitch and their carries as the clock's last reading left them,
 * and how long before this reading that was. The view can be set more than once
 * at one reading, and only the last one reaches the frame: a script's CAM_FOLLOW
 * sets one in the middle of a step, about the tile of the object to follow, and
 * the Auto camera's update replaces it. Each starts from here, so a view nobody
 * sees leaves nothing behind. */
static struct {
    S32 Lift, Pitch, LiftCarry, PitchCarry;
} FollowCamHeightWas;
static S32 FollowCamHeightDt = 0;
static S32 FollowCamHeightAtOnce = FALSE; /* no glide at this reading: a cut, or a clock that jumped */

void FollowCamNoteShotAim(S32 lookX, S32 lookY, S32 lookZ) {
    S32 lift = 0;

    /* The ground is only known inside the section. A shot aimed past its edge
     * says nothing about how high it meant to be. */
    if (lookX >= 0 AND lookX < 32768 AND lookZ >= 0 AND lookZ < 32768)
        lift = lookY - PtrCalculAltitudeY(lookX, lookZ);
    if (lift < 0)
        lift = 0;
    if (lift > FOLLOW_CAM_ZONE_HEIGHT_MAX_LIFT)
        lift = FOLLOW_CAM_ZONE_HEIGHT_MAX_LIFT;
    FollowCamShotAimLift = lift;
}

/* The ground at (x, z), or `outside` past the section, where it is not known. */
static S32 FollowCamHeightGround(S32 x, S32 z, S32 outside) {
    if (x < 0 OR x >= 32768 OR z < 0 OR z >= 32768)
        return outside;
    return PtrCalculAltitudeY(x, z);
}

/* The pitch, no lower than `alpha`, that keeps the eye of a view about (lx, ly,
 * lz) at `beta` and `dist` FOLLOW_CAM_ZONE_HEIGHT_FLOOR over the ground under it,
 * and the line from it to the look-at point `clear` over the ground along the
 * way. Past the section the ground is taken to be at `feetY`. */
static S32 FollowCamHeightPitchFor(S32 lx, S32 ly, S32 lz, S32 feetY, S32 alpha, S32 beta, S32 dist, S32 clear) {
    static const S32 frac[] = {40, 55, 70, 85};
    double b = beta * (2.0 * M_PI / 4096.0);
    S32 need = alpha;

    if (dist <= 0)
        return alpha;
    /* The eye moves in as the pitch rises, so the ground under it is read again. */
    for (S32 it = 0; it < 4; it++) {
        double a = need * (2.0 * M_PI / 4096.0);
        double ox = -dist * cos(a) * sin(b), oz = dist * cos(a) * cos(b);
        double want = (FollowCamHeightGround(lx + (S32)ox, lz + (S32)oz, feetY) + FOLLOW_CAM_ZONE_HEIGHT_FLOOR - ly) / (double)dist;
        S32 i;

        for (i = 0; i < 4; i++) {
            S32 sx = lx + (S32)(ox * frac[i] / 100), sz = lz + (S32)(oz * frac[i] / 100);
            if (sx >= 0 AND sx < 32768 AND sz >= 0 AND sz < 32768) {
                double w = (PtrCalculAltitudeY(sx, sz) + clear - ly) * 100.0 / (frac[i] * (double)dist);
                if (w > want)
                    want = w;
            }
        }
        if (want > 0.9)
            want = 0.9; /* about 64 degrees: past that the hero is looked down on, not followed */
        if (want <= sin(a))
            break;
        need = (S32)(asin(want) * (4096.0 / (2.0 * M_PI))) + 1;
    }
    return need;
}

/* For each view set: what cam_zone_height wants added now, eased in time so
 * it reads the same at any frame rate. `cut` puts it there at once. */
static void FollowCamHeightStep(S32 cut) {
    S32 wantLift = 0, wantPitch = 0;
    S32 lent = FollowCamZoneHeight AND FollowCamLoan AND !CameraZone AND !FollowCamShotStays();
    U32 now = TimerRefHR;
    S32 dt;

    if (now != FollowCamHeightTime) {
        FollowCamHeightDt = (S32)(now - FollowCamHeightTime);
        FollowCamHeightAtOnce = FollowCamHeightDt > 250;
        FollowCamHeightTime = now;
        FollowCamHeightWas.Lift = FollowCamHeightLift;
        FollowCamHeightWas.Pitch = FollowCamHeightPitch;
        FollowCamHeightWas.LiftCarry = FollowCamHeightLiftCarry;
        FollowCamHeightWas.PitchCarry = FollowCamHeightPitchCarry;
    } else {
        FollowCamHeightLift = FollowCamHeightWas.Lift;
        FollowCamHeightPitch = FollowCamHeightWas.Pitch;
        FollowCamHeightLiftCarry = FollowCamHeightWas.LiftCarry;
        FollowCamHeightPitchCarry = FollowCamHeightWas.PitchCarry;
    }
    dt = FollowCamHeightDt;
    if (cut)
        FollowCamHeightAtOnce = TRUE;

    /* Aim high only while the pitch on screen is still the shot's: it was
     * written for a view about a raised point. And only as far as the eye
     * needs it: up to FOLLOW_CAM_ZONE_HEIGHT_FLOOR over the ground under the
     * hero, never past the height the shot itself aimed at. A shot steep
     * enough to keep the eye up on its own, or a hero already high (flying,
     * on a ledge over a drop), gets nothing. Some shots aim at something far
     * off and high, which is no reason to look over the hero. */
    if (lent AND FollowCamInShotBox AND(FollowCamLoan & FOLLOW_CAM_LOAN_PITCH) AND !(FollowCamLoan & FOLLOW_CAM_LOAN_RETURNING)) {
        T_OBJ_3D *hero = &ListObjet[NumObjFollow].Obj; /* the look-at point leads him: read the ground where he is */
        S32 alpha = AlphaCam + FollowCamRenderExtraPitch();
        S32 eyeOverHero = (S32)(VueDistance * sin(alpha * (2.0 * M_PI / 4096.0)));

        wantLift = FollowCamHeightGround(hero->X, hero->Z, hero->Y) + FOLLOW_CAM_ZONE_HEIGHT_FLOOR - (hero->Y + eyeOverHero);
        if (wantLift > FollowCamShotAimLift)
            wantLift = FollowCamShotAimLift;
        if (wantLift < 0)
            wantLift = 0;
    }
    if (lent) {
        S32 alpha = AlphaCam + FollowCamRenderExtraPitch();
        wantPitch = FollowCamHeightPitchFor(VueOffsetX, VueOffsetY + wantLift, VueOffsetZ, VueOffsetY,
                                            alpha, BetaCam, VueDistance, FollowCamGroundClearance) -
                    alpha;
        if (wantPitch < 0)
            wantPitch = 0;
    }

    if (FollowCamHeightAtOnce) {
        FollowCamHeightLift = wantLift;
        FollowCamHeightPitch = wantPitch;
        FollowCamHeightLiftCarry = 0;
        FollowCamHeightPitchCarry = 0;
        return;
    }
    if (dt <= 0)
        return; /* a clock set back */
    FollowCamHeightLift += FollowCamEaseStepMs(wantLift - FollowCamHeightLift, dt, FOLLOW_CAM_ZONE_HEIGHT_EASE_MS,
                                               FOLLOW_CAM_ZONE_HEIGHT_BRAKE_RATE, &FollowCamHeightLiftCarry);
    FollowCamHeightPitch += FollowCamEaseStepMs(wantPitch - FollowCamHeightPitch, dt, FOLLOW_CAM_ZONE_HEIGHT_EASE_MS,
                                                FOLLOW_CAM_ZONE_HEIGHT_BRAKE_RATE, &FollowCamHeightPitchCarry);
}

/* The view the globals describe, as the scene render sets it, with what
 * cam_zone_height adds (nothing while it is off). */
static void FollowCamGlobalView(T_FOLLOW_CAM_VIEW *v) {
    v->X = VueOffsetX;
    v->Y = VueOffsetY + FollowCamHeightLift;
    v->Z = VueOffsetZ;
    v->Alpha = AlphaCam + FollowCamRenderExtraPitch() + FollowCamHeightPitch;
    v->Beta = BetaCam;
    v->Gamma = GammaCam;
    v->Dist = VueDistance;
}

static S32 FollowCamBlendWeightNow(void) {
    S32 elapsed = (S32)(TimerRefHR - FollowCamBlendStart);

    /* A clock set back with no cut to say so (a load is one, and stops the
     * blend) would hold the view at the start for good. Finish instead. */
    if (elapsed < 0)
        return 1000;
    return FollowCamBlendWeight(elapsed - FollowCamBlendHold, FollowCamBlendDur - FollowCamBlendHold);
}

/* `w` thousandths of the way from the view the blend started at toward the
 * globals' view as it is now. Toward the view as it is now and not as it was
 * when the blend started, because the Auto camera's own view moves on every
 * update, and a blend toward where it was would land somewhere it has already
 * left. */
static void FollowCamBlendView(T_FOLLOW_CAM_VIEW *v, S32 w) {
    FollowCamGlobalView(v);
    v->X = FollowCamBlendValue(FollowCamBlendFrom.X, v->X, w);
    v->Y = FollowCamBlendValue(FollowCamBlendFrom.Y, v->Y, w);
    v->Z = FollowCamBlendValue(FollowCamBlendFrom.Z, v->Z, w);
    v->Alpha = FollowCamBlendAngle(FollowCamBlendFrom.Alpha, v->Alpha, w); /* a shot from below is written as just under a whole turn */
    FollowCamBlendTurned = FollowCamBlendTurn(FollowCamBlendFrom.Beta, v->Beta, FollowCamBlendTurned);
    v->Beta = (FollowCamBlendFrom.Beta + FollowCamBlendValue(0, FollowCamBlendTurned, w)) & 4095;
    v->Gamma = FollowCamBlendAngle(FollowCamBlendFrom.Gamma, v->Gamma, w);
    v->Dist = FollowCamBlendValue(FollowCamBlendFrom.Dist, v->Dist, w);
}

/* What the frame shows: the globals' view, or while a blend runs, the blend's,
 * with the pitch it adds on its way for him to stay in sight. */
static void FollowCamShownView(T_FOLLOW_CAM_VIEW *v) {
    S32 w, rise;

    if (!FollowCamBlendOn) {
        FollowCamGlobalView(v);
        return;
    }

    w = FollowCamBlendWeightNow();
    FollowCamBlendView(v, w);
    rise = FollowCamBlendRiseAt(FollowCamBlendRise, w);
    if (rise > 0) {
        S32 most = FOLLOW_CAM_OBSTRUCT_CLIMB_PITCH - FollowCamAngleDiff(v->Alpha, 0);

        if (rise > most)
            rise = most;
        if (rise > 0)
            v->Alpha = (v->Alpha + rise) & 4095;
    }
}

/* Whether a scenery box is a roof over the hero: it covers the spot he stands
 * on and starts above the height the search aims at. The camera sees him from
 * the side, under it, and a steeper view only puts it between them. */
static S32 FollowCamIsRoof(const T_DECORS *dec, const T_OBJ_3D *ptr3d) {
    return !(dec->Body & DEC_INVISIBLE) AND dec->YMin > ptr3d->Y + 512 AND dec->XMin <= ptr3d->X AND dec->XMax >= ptr3d->X AND dec->ZMin <= ptr3d->Z AND dec->ZMax >= ptr3d->Z;
}

/* Whether something stands between the followed object, `height` over its feet,
 * and the eye of a view tilted to `alpha`: the ground, and with `boxes` the
 * scenery, by the boxes round it. Past the section the ground is not known. */
static S32 FollowCamLineBlocked(const T_FOLLOW_CAM_VIEW *v, S32 alpha, S32 height, S32 boxes) {
    T_OBJ_3D *ptr3d = &ListObjet[NumObjFollow].Obj;
    double a = alpha * (2.0 * M_PI / 4096.0), b = v->Beta * (2.0 * M_PI / 4096.0);
    double dx = v->X - v->Dist * cos(a) * sin(b) - ptr3d->X;
    double dy = v->Y + v->Dist * sin(a) - (ptr3d->Y + height);
    double dz = v->Z + v->Dist * cos(a) * cos(b) - ptr3d->Z;
    S32 steps = v->Dist / FOLLOW_CAM_BLEND_RISE_STEP;
    S32 n, i;

    for (n = 1; n <= steps; n++) {
        S32 x = ptr3d->X + (S32)(dx * n / steps);
        S32 y = ptr3d->Y + height + (S32)(dy * n / steps);
        S32 z = ptr3d->Z + (S32)(dz * n / steps);

        if (x < 0 OR x >= 32768 OR z < 0 OR z >= 32768)
            return FALSE;
        if (PtrCalculAltitudeY(x, z) > y)
            return TRUE;
        for (i = 0; boxes AND i < NbObjDecors; i++) {
            if (TestZVDecors(x, y, z, &ListDecors[i]) AND !FollowCamIsRoof(&ListDecors[i], ptr3d))
                return TRUE;
        }
    }
    return FALSE;
}

/* How much steeper a view of a blend has to be to show him. 0 while the top of
 * him shows as it is, and where no pitch the clearance may use would show him.
 * Steeper until he shows from the waist up, not only the top of his hat. */
static S32 FollowCamBlendNeed(const T_FOLLOW_CAM_VIEW *v, S32 boxes) {
    S32 height = ListObjet[NumObjFollow].YMax;
    S32 alpha = FollowCamAngleDiff(v->Alpha, 0); /* a shot from below is written as just under a whole turn */
    S32 a;

    if (!FollowCamLineBlocked(v, alpha, height, boxes))
        return 0;
    for (a = alpha + FOLLOW_CAM_BLEND_RISE_TILT; a <= FOLLOW_CAM_OBSTRUCT_CLIMB_PITCH; a += FOLLOW_CAM_BLEND_RISE_TILT) {
        if (!FollowCamLineBlocked(v, a, height / 2, boxes))
            return a - alpha;
    }
    return 0;
}

/* cam_obstruct, while a blend runs: the rise that clears what is still ahead on
 * its way. Worked out when the blend starts, which is before anything hides him,
 * and again as it goes, since he walks meanwhile. It only grows, so the view
 * goes up once and comes down once.
 *
 * The ground is known exactly, so a way that is clear stays as it is. The boxes
 * round the scenery are larger than what is drawn, and are asked only once he
 * has been drawn hidden and the ground is not what does it. */
static void FollowCamBlendRiseStep(void) {
    T_FOLLOW_CAM_VIEW v;
    S32 now = FollowCamBlendWeightNow();
    S32 dt = (S32)(TimerRefHR - FollowCamBlendRiseTime);
    S32 want = 0;
    S32 i;

    if (FollowCamBlendRiseSet AND dt == 0)
        return; /* drawn, or centred, twice on one reading of the clock */

    /* Not at the very ends, where the rise adds next to nothing: a view that
     * hides him there is one of the two the blend runs between. */
    for (i = 2; i <= FOLLOW_CAM_BLEND_RISE_POINTS - 2; i++) {
        S32 w = i * 1000 / FOLLOW_CAM_BLEND_RISE_POINTS;
        S32 rise;

        if (w < now)
            continue;
        FollowCamBlendView(&v, w);
        rise = FollowCamBlendRiseFor(FollowCamBlendNeed(&v, FollowCamBlendLost), w);
        if (rise > want)
            want = rise;
    }
    if (want > FOLLOW_CAM_BLEND_RISE_MAX)
        want = FOLLOW_CAM_BLEND_RISE_MAX;

    if (!FollowCamBlendRiseSet)
        FollowCamBlendRise = want;
    else if (want > FollowCamBlendRise)
        FollowCamBlendRise += FollowCamEaseStepMs(want - FollowCamBlendRise, dt, FOLLOW_CAM_BLEND_RISE_MS,
                                                  FOLLOW_CAM_BLEND_RISE_MIN_RATE, &FollowCamBlendRiseCarry);
    FollowCamBlendRiseSet = TRUE;
    FollowCamBlendRiseTime = TimerRefHR;
}

/* Whether a blend over `ms` may start from what the frame last showed. Only when
 * that was the Auto camera's view of this scene, shown with no cut since. A scene
 * change, a building, a cutscene and the recentres nobody asked for are cuts
 * already, and a blend from the view before one of them would sweep across the
 * cut instead of hiding a jump. The one scene change that is no cut is the seam
 * between two outdoor scenes, which moves the view with it
 * (FollowCamMoveOverSeam). */
static S32 FollowCamBlendable(S32 ms) {
    return ms > 0 AND FollowCamBlendApplies() AND FollowCamShownLive AND FollowCamShownCube == NumCube AND !FollowCamCutThisStep;
}

/* A shot has just taken the view, or given it back, or Center camera has moved
 * it: start a blend over `ms` from what the frame last showed, once that has
 * been held for `hold`. */
static void FollowCamBlendFromShown(S32 ms, S32 hold) {
    FollowCamBlendOn = FollowCamBlendable(ms);
    if (!FollowCamBlendOn)
        return;

    FollowCamBlendFrom = FollowCamShown;
    FollowCamBlendStart = TimerRefHR;
    FollowCamBlendDur = hold + ms;
    FollowCamBlendHold = hold;
    FollowCamBlendTurned = 0;
    FollowCamBlendRise = 0;
    FollowCamBlendRiseSet = FALSE;
    FollowCamBlendRiseCarry = 0;
    FollowCamBlendLost = FALSE;
}

/* How long the blend of a shot that takes the view or gives it back is. After a
 * sign it is the one back from its shot, to the Auto camera or to the shot of a
 * zone the hero stands in, and has a length of its own (cam_sign_blend_ms). */
static S32 FollowCamShotMs(void) {
    if (FollowCamSignBlendMs > 0 AND FollowCamFrame <= FollowCamSignUntil)
        return FollowCamSignBlendMs;
    return FollowCamShotBlendMs;
}

/* The camera was put somewhere on purpose: no blend runs across it. */
static void FollowCamBlendCut(void) {
    FollowCamHeldCube = -1;
    FollowCamBlendOn = FALSE;
    FollowCamShotHadView = FALSE;
    FollowCamCentered = 0;
    FollowCamCenterHold = 0;
    FollowCamCutThisStep = TRUE;
}

/* camtrace: one line per frame describing where the camera is and who is deciding
 * that.
 *
 * Emitted from the main loop rather than from the Auto camera's own update, which
 * runs only while the Auto camera holds the view: a trace written from in there
 * can never report a camera zone, a cutscene, an interior or the classic camera,
 * because it does not run in any of them. Those are most of the camera system and
 * all of the moments it changes hands.
 *
 * `step` is BetaCam's movement since the previous frame, so it counts whoever
 * moved it -- the Auto camera's lerp, a zone's authored angle, a scripted order,
 * or the classic camera's quarter turns -- rather than only the one writer the
 * old placement could see. `zone` and `forced` separate the frame a camera zone
 * re-aims the view from the state of being under its shot. `inshot` is the hero
 * standing in the box of a zone that has fired, which for a zone that fires once
 * is the only sign he is still there, and `loan` is what the Auto camera still
 * owes back from a shot (1 yaw, 2 pitch, 4 on its way back; always 0 unless
 * cam_zone_return or cam_zone_anchor is on). `obs` is the pitch the obstruction
 * and ground clearances are adding to `alpha` for the render (always 0 unless
 * cam_obstruct or cam_ground is on; below 0 under a roof, where it takes the
 * player's tilt back). `hid` is what the render since the last line made of the
 * followed object: 0 seen, 1 drawn fully hidden and left so, 2 hidden with the
 * clearance still on its way up, 3 hidden and the camera sent back behind it.
 * `dt` is the milliseconds the Auto camera's update was paced by on this frame:
 * 0 on a frame it did not run, and on the first one after a frame without it.
 * `tlag` is how far the look-at point trails the spot ahead of the hero, in world
 * units along the ground (always 0 with cam_target_ms 0, and on a frame the
 * update did not run).
 * `vx` `vy` `vz` are the look-at point. `blend` is the milliseconds left of a
 * blend into or out of a scripted shot (never with cam_shot_blend_ms and
 * cam_sign_blend_ms 0) or on Center camera (never with cam_center_blend_ms 0),
 * 0 when none runs, and
 * `sbeta` `salpha` `sdist` `sx` `sy` `sz` are the view the frame shows, which
 * differs from the ones before only while one runs; the shown pitch includes
 * `obs`. `fobj` is the object the camera follows (0 is
 * the hero; a script's CAM_FOLLOW changes it), `auto` is 1 on a frame the Auto
 * camera's update ran, and `hxh` `hzh` are the hero's own position, which differ
 * from `hxw` `hzw` while the camera follows something else. A `[cam] follow`
 * line marks each change of the followed object, or of whether the Auto camera
 * is steering by one that is not the hero. */
void FollowCamTrace(void) {
    static S32 prevFollow = -1;
    static S32 prevAutoOther = -1;
    static S32 prevBeta = 0;
    static S32 prevX = 0;
    static S32 prevZ = 0;
    static S32 primed = FALSE;

    T_OBJ_3D *ptr3d = &ListObjet[NumObjFollow].Obj;
    S32 step;
    S32 moving;
    S32 blendLeft = 0;
    T_FOLLOW_CAM_VIEW shown;

    if (!DbgCamTrace) {
        /* Keep the references current while the trace is off, so switching it on
         * mid-run reports a real step rather than the distance back to whenever
         * it was last on. */
        prevBeta = BetaCam;
        prevX = ptr3d->X;
        prevZ = ptr3d->Z;
        primed = TRUE;
        return;
    }

    /* The first traced frame has nothing to measure against, and reporting the
     * distance from an unset reference would put a step of a couple of thousand
     * units at the top of the run -- which is the shape of the very defects these
     * traces are read for, and would be picked up by anything scanning for the
     * largest movement. */
    step = 0;
    moving = 0;
    if (primed) {
        step = BetaCam - prevBeta;
        if (step > 2048)
            step -= 4096;
        if (step < -2048)
            step += 4096;

        moving = (ptr3d->X != prevX OR ptr3d->Z != prevZ);
    }
    primed = TRUE;

    FollowCamShownView(&shown);
    if (FollowCamBlendOn) {
        blendLeft = FollowCamBlendDur - (S32)(TimerRefHR - FollowCamBlendStart);
        if (blendLeft < 1)
            blendLeft = 1; /* on until the frame that shows its end */
    }

    S32 isoPanX, isoPanY;

    FollowCamIsoPan(&isoPanX, &isoPanY);

    /* camt: the iso camera is on its tile's corner, so the pan is whole pixels (FollowCamIsoCentre). */
    S32 autoRan = (FollowCamEaseFrame == FollowCamFrame);
    S32 isoOnTile = (CameraX == StartXCube * SIZE_BRICK_XZ) && (CameraY == StartYCube * SIZE_BRICK_Y) &&
                    (CameraZ == StartZCube * SIZE_BRICK_XZ);

    Log_Info("[cam] heroBeta %4d add %4d beta %4d target %4d step %5d delay %3d orbit %d moving %d "
             "zone %d forced %d cine %d follow %d ext %d vue %d alpha %4d dist %6d inshot %d loan %d obs %d hid %d "
             "dt %3d tlag %4d vx %6d vy %5d vz %6d blend %4d sbeta %4d salpha %4d sdist %6d sx %6d sy %5d sz %6d "
             "iso %d tx %d ty %d tz %d hx %d hz %d hxw %6d hzw %6d vxw %6d vzw %6d "
             "lagx %d lagy %d lagz %d panx %d pany %d camt %d ibl %d fobj %d auto %d hxh %6d hzh %6d",
             (int)ptr3d->Beta, (int)AddBetaCam, (int)BetaCam, (int)FollowCamTargetBeta,
             (int)step, (int)FollowCamReengageDelay, (int)ManualCameraOrbitActive, (int)moving,
             (int)CameraZone, (int)FlagCameraForcee, (int)CinemaMode, (int)FollowCamera,
             (int)(CubeMode == CUBE_EXTERIEUR), (int)VueCamera, (int)AlphaCam, (int)VueDistance,
             (int)FollowCamInShotBox, (int)FollowCamLoan, (int)FollowCamObstructExtra, (int)FollowCamHiddenSeen,
             (int)FollowCamEaseDt,
             (int)((FollowCamEaseFrame == FollowCamFrame) ? Distance2D(0, 0, FollowCamTargetLagX / 1000, FollowCamTargetLagZ / 1000) : 0),
             (int)VueOffsetX, (int)VueOffsetY, (int)VueOffsetZ,
             (int)blendLeft, (int)shown.Beta, (int)shown.Alpha, (int)shown.Dist, (int)shown.X, (int)shown.Y, (int)shown.Z,
             (int)FollowCamInterior, (int)StartXCube, (int)StartYCube, (int)StartZCube,
             (int)(ptr3d->X / SIZE_BRICK_XZ), (int)(ptr3d->Z / SIZE_BRICK_XZ),
             (int)ptr3d->X, (int)ptr3d->Z,
             (int)FollowCamIsoViewX, (int)FollowCamIsoViewZ,
             (int)(FollowCamIsoViewX - StartXCube * SIZE_BRICK_XZ),
             (int)(FollowCamIsoViewY - StartYCube * SIZE_BRICK_Y),
             (int)(FollowCamIsoViewZ - StartZCube * SIZE_BRICK_XZ),
             (int)isoPanX, (int)isoPanY, (int)isoOnTile, (int)iso_blend_left(),
             (int)NumObjFollow, (int)autoRan, (int)ListObjet[NUM_PERSO].Obj.X, (int)ListObjet[NUM_PERSO].Obj.Z);
    FollowCamHiddenSeen = 0;

    {
        S32 autoOther = autoRan AND NumObjFollow != NUM_PERSO;
        if ((S32)NumObjFollow != prevFollow OR autoOther != prevAutoOther) {
            Log_Info("[cam] follow obj %d cube %d auto %d cine %d zone %d", (int)NumObjFollow, (int)NumCube,
                     (int)autoRan, (int)CinemaMode, (int)CameraZone);
            prevFollow = NumObjFollow;
            prevAutoOther = autoOther;
        }
    }

    prevBeta = BetaCam;
    prevX = ptr3d->X;
    prevZ = ptr3d->Z;
}

/* Whether the yaw still has ground to make up on its target.
 *
 * The per-frame lerp stops inside its snap threshold: within it the camera is
 * left where it is until something else redraws the frame, up to a degree off.
 * The timed ease lands on the target, so what is left inside the threshold is
 * still owed. But only while the lerp is free to pay it: during the grace after
 * a manual pan the camera is held off its target on purpose, and calling that
 * owed would redraw the scene on every frame the hero stood still. An orbit is
 * free to pay it too: it is what lands the camera where the mouse put it. */
static S32 FollowCamCatchupOwed(S32 catchupDiff) {
    if (catchupDiff > FOLLOW_CAM_ROT_THRESHOLD OR catchupDiff < -FOLLOW_CAM_ROT_THRESHOLD)
        return TRUE;

    return catchupDiff != 0 AND(ManualCameraOrbitActive OR(FollowCamEaseMs > 0 AND FollowCamReengageDelay == 0));
}

/* Whether anything keeps the view clear with extra pitch. */
static S32 FollowCamClears(void) {
    return FollowCamObstruct OR FollowCamGround;
}

/* The follow camera re-renders when the hero moved or turned, the player panned,
 * BetaCam still has catch-up pending, the zoom/elevation changed, or the extra
 * pitch / manual hold / look-at point are still settling (the last three keep
 * this true so they finish easing while the hero stands still). */
static S32 FollowCamNeedsUpdate(T_OBJ_3D *ptr3d, S32 catchupDiff) {
    return ptr3d->X != FollowCamPrevHeroX OR ptr3d->Y != FollowCamPrevHeroY OR ptr3d->Z != FollowCamPrevHeroZ OR ptr3d->Beta != FollowCamPrevHeroBeta OR AddBetaCam != FollowCamPrevAddBeta OR FollowCamCatchupOwed(catchupDiff) OR FollowCamBaseDist != FollowCamPrevBaseDist OR AlphaCam != FollowCamPrevAlphaCam OR(FollowCamClears() AND(FollowCamObstructExtra != FollowCamObstructTarget OR FollowCamObstructSnap)) OR FollowCamManualHold OR FollowCamTargetLagX OR FollowCamTargetLagY OR FollowCamTargetLagZ;
}

/* The length the arm is on its way to: the player's zoom, or with
 * cam_pitch_zoom on, what the camera's pitch makes of it.
 *
 * The pitch is the Auto camera's own. A scripted shot's is lent and goes back on
 * leaving its box, and an arm that followed it would run in and out on the way;
 * the pitch it goes back to is taken for as long as it is out. What cam_obstruct
 * and cam_zone_height add for the frame is not counted either: an arm that went
 * out as the view climbs over a wall would move the eye behind the next one. */
static S32 FollowCamWantedDist(void) {
    S32 alpha = (FollowCamLoan & FOLLOW_CAM_LOAN_PITCH) ? FollowCamLentAlpha : AlphaCam;

    if (!FollowCamPitchZoom)
        return FollowCamBaseDist;

    return FollowCamPitchZoomDist(FollowCamBaseDist, alpha, FOLLOW_CAM_ALPHA_MIN, FOLLOW_CAM_PITCH_ZOOM_FULL,
                                  FOLLOW_CAM_PITCH_ZOOM_NEAREST, FOLLOW_CAM_PITCH_ZOOM_LOW_PERCENT);
}

/* The eases paced by the clock start over: the next update is not timed from
 * the last one, and the look-at point is back on its spot. For a frame the
 * update did not run on, and for every moment the camera is put somewhere with
 * a cut. */
static void FollowCamEaseRestart(void) {
    FollowCamEaseClockRuns = FALSE;
    FollowCamArmCarry = 0;
    FollowCamYawCarry = 0;
    FollowCamTargetLagX = FollowCamTargetLagY = FollowCamTargetLagZ = 0;
    FollowCamTargetKnown = FALSE;
}

/* How long this update is paced by, in milliseconds of the game clock, and the
 * clock read for the next one. The game clock and not the host's: it stands
 * still in a menu, and it is the one a session replay reproduces.
 *
 * 0 when the previous update was not on the previous frame. A camera zone, a
 * cutscene or a building may have had the view for any length of time, and
 * spent in one step that time would be a jump on the first frame back. A frame
 * longer than FOLLOW_CAM_EASE_DT_MAX is paced as one of that length, so a stall
 * is not a jump either. That also covers a clock a loaded save has set back,
 * which reads as a very long frame. */
static S32 FollowCamEaseTick(void) {
    U32 now = TimerRefHR;
    S32 dtMs = 0;

    if (FollowCamEaseClockRuns AND FollowCamFrame - FollowCamEaseFrame == 1) {
        U32 gone = now - FollowCamEaseClock;

        dtMs = (gone > FOLLOW_CAM_EASE_DT_MAX) ? FOLLOW_CAM_EASE_DT_MAX : (S32)gone;
    } else {
        FollowCamEaseRestart();
    }

    FollowCamEaseClock = now;
    FollowCamEaseFrame = FollowCamFrame;
    FollowCamEaseClockRuns = TRUE;
    FollowCamEaseDt = dtMs;

    return dtMs;
}

/* cam_target_ms. The camera looks at a spot ahead of the hero, which the caller
 * has just put in VueOffsetX/Y/Z. Pinned there, the view starts and stops on
 * the frame he does. With the setting on, what the camera looks at trails that
 * spot and closes on it with the setting's time constant.
 *
 * What is kept is how far it trails, not where it is. The seam between two
 * outdoor scenes renumbers the world under the hero without moving him on
 * screen, and a place remembered in the old scene's coordinates would be a
 * scene's width away in the new one's. So each update the trail grows by as far
 * as the spot moved, as though the look-at point had stayed put in the world,
 * and then closes. A spot that moved further than anything walks in one update
 * was not walked there, and the trail is left as it was.
 *
 * The three axes close as one, so the view goes straight to its spot. */
static void FollowCamEaseLookAt(S32 dtMs) {
    S32 spotX = VueOffsetX, spotY = VueOffsetY, spotZ = VueOffsetZ;

    if (FollowCamTargetMs <= 0) {
        FollowCamTargetLagX = FollowCamTargetLagY = FollowCamTargetLagZ = 0;
        FollowCamTargetKnown = FALSE;
        return;
    }

    if (FollowCamTargetKnown) {
        S32 dx = spotX - FollowCamTargetSpotX;
        S32 dy = spotY - FollowCamTargetSpotY;
        S32 dz = spotZ - FollowCamTargetSpotZ;

        if (dx <= FOLLOW_CAM_TARGET_JUMP AND dx >= -FOLLOW_CAM_TARGET_JUMP AND dy <= FOLLOW_CAM_TARGET_JUMP AND dy >= -FOLLOW_CAM_TARGET_JUMP AND dz <= FOLLOW_CAM_TARGET_JUMP AND dz >= -FOLLOW_CAM_TARGET_JUMP) {
            FollowCamTargetLagX -= dx * 1000;
            FollowCamTargetLagY -= dy * 1000;
            FollowCamTargetLagZ -= dz * 1000;

            FollowCamEaseVectorMs(&FollowCamTargetLagX, &FollowCamTargetLagY, &FollowCamTargetLagZ,
                                  dtMs, FollowCamTargetMs, FOLLOW_CAM_TARGET_BRAKE_RATE);
        }
        /* else the trail is held for this update, neither grown nor closed:
         * how far the hero walked across the jump is not known, and closing
         * without growing would pull the view toward him by a step. */
    }

    FollowCamTargetSpotX = spotX;
    FollowCamTargetSpotY = spotY;
    FollowCamTargetSpotZ = spotZ;
    FollowCamTargetKnown = TRUE;

    VueOffsetX = spotX + FollowCamTargetLagX / 1000;
    VueOffsetY = spotY + FollowCamTargetLagY / 1000;
    VueOffsetZ = spotZ + FollowCamTargetLagZ / 1000;
}

/* The pitch the classic obstruction search wants for the camera as it stands:
 * its march out along the boom over terrain, scenery boxes and scripted
 * objects, asked as a question. SearchCameraPos answers by writing AlphaCam,
 * the eye and the target, so each is put back. It reads AlphaCam, BetaCam and
 * VueDistance, which the caller has set to the view about to be rendered.
 *
 * The search looks down over any box the boom passes through, and over a roof
 * he stands under that hides him, so the roofs are left out of it. */
static S32 FollowCamNeededPitch(T_OBJ_3D *ptr3d) {
    S32 saveAlpha = AlphaCam;
    S32 saveOffX = VueOffsetX, saveOffY = VueOffsetY, saveOffZ = VueOffsetZ;
    S32 savePosX = CamPosX, savePosY = CamPosY, savePosZ = CamPosZ;
    T_DECORS *roofs[FOLLOW_CAM_OBSTRUCT_ROOFS_MAX];
    S32 nbRoofs = 0;
    S32 needed;
    S32 i;

    for (i = 0; i < NbObjDecors AND nbRoofs < FOLLOW_CAM_OBSTRUCT_ROOFS_MAX; i++) {
        if (FollowCamIsRoof(&ListDecors[i], ptr3d)) {
            ListDecors[i].Body |= DEC_INVISIBLE;
            roofs[nbRoofs++] = &ListDecors[i];
        }
    }

    SearchPastDecors = FollowCamSeesPast();
    SearchCameraPos(ptr3d->X, ptr3d->Y, ptr3d->Z, ptr3d->Beta, 1);
    SearchPastDecors = FALSE;
    needed = AlphaCam;

    for (i = 0; i < nbRoofs; i++)
        roofs[i]->Body &= ~DEC_INVISIBLE;

    AlphaCam = saveAlpha;
    VueOffsetX = saveOffX;
    VueOffsetY = saveOffY;
    VueOffsetZ = saveOffZ;
    CamPosX = savePosX;
    CamPosY = savePosY;
    CamPosZ = savePosZ;

    return needed;
}

/* cam_world_anchor. The update aims behind the hero, offset by AddBetaCam, so a
 * turn of his moves the target by as much. With the setting on, the turn he has
 * made since the last update is taken back out of the offset, which leaves the
 * target where it was in the world. Whatever else wrote the offset in between
 * (an orbit, the pan keys, the quarter-turn key, a script) is kept, so the
 * player still turns the camera and only the hero no longer does.
 *
 * With the setting off it is taken out only while the player orbits, the
 * follow-through included. The orbit's lerp is tight on the target, so the turn
 * would reach the camera whole and outrun the stick; taken out, the stick alone
 * decides which way the camera goes and how fast. The follow resumes from the
 * offset the player lets go at.
 *
 * Only across consecutive updates. After a frame without one (a camera zone, a
 * cutscene, a building) or a cut, the offset is taken as it stands: whoever had
 * the view has set it for the facing the hero has now.
 *
 * What a scripted shot owes back for the yaw is a world direction too, for as
 * long as the anchor is on: the pan it was lent is re-solved against his facing
 * now, from the facing it was measured at. That one is kept across gaps as
 * well, since a shot that holds the view keeps this update from running for as
 * long as he stays in its box. */
static void FollowCamWorldAnchorStep(T_OBJ_3D *ptr3d, S32 consecutive) {
    S32 heroBeta = ptr3d->Beta & 4095;

    if (consecutive AND(FollowCamWorldAnchor OR ManualCameraOrbitActive))
        AddBetaCam = (AddBetaCam - (heroBeta - FollowCamAnchorHeroBeta)) & 4095;

    if (FollowCamWorldAnchor AND(FollowCamLoan & FOLLOW_CAM_LOAN_YAW)) {
        FollowCamLentPan = FollowCamPanForAngle(FollowCamTargetBetaFor(FollowCamLentPan, FollowCamLentHeroBeta), heroBeta);
        FollowCamLentHeroBeta = heroBeta;
    }

    FollowCamAnchorHeroBeta = heroBeta;
}

/* cam_ground. The pitch, no lower than the player's, that keeps the view out of
 * the ground (FollowCamHeightPitchFor), now and over the next
 * FOLLOW_CAM_GROUND_AHEAD_MS. The extra this becomes takes a while to ease in,
 * and a hill the camera comes round into fills the picture with black in less.
 * What is needed later than FOLLOW_CAM_GROUND_LEAD_MS from now is asked for as
 * much lower as the pitch can still rise by then, so the rise starts early and
 * not all at once.
 *
 * For what is ahead the hero walks on as he did since the last update, and the
 * camera goes on coming round to its target, which cam_world_return brings back
 * behind him by the ground he walks. */
static S32 FollowCamGroundPitch(T_OBJ_3D *ptr3d, S32 consecutive, S32 clear) {
    S32 dx = ptr3d->X - FollowCamPrevHeroX, dz = ptr3d->Z - FollowCamPrevHeroZ;
    S32 pan = FollowCamAngleDiff(AddBetaCam & 4095, 0);
    S32 beta = BetaCam;
    double keepPan = 1, turn = 0;
    S32 need = AlphaCam;
    S32 ahead;

    if (!consecutive OR FollowCamEaseDt <= 0 OR abs(dx) > FOLLOW_CAM_TARGET_JUMP OR abs(dz) > FOLLOW_CAM_TARGET_JUMP) {
        dx = dz = 0;
    } else {
        dx = dx * FOLLOW_CAM_GROUND_AHEAD_STEP / FollowCamEaseDt;
        dz = dz * FOLLOW_CAM_GROUND_AHEAD_STEP / FollowCamEaseDt;
        /* He is set down a stride or two on when he walks into the next scene,
         * and that is not how fast he goes on. */
        if (abs(dx) > FOLLOW_CAM_GROUND_AHEAD_MAX OR abs(dz) > FOLLOW_CAM_GROUND_AHEAD_MAX)
            dx = dz = 0;
    }
    if (FollowCamReengageDelay == 0) {
        turn = 1 - exp(-(double)FOLLOW_CAM_GROUND_AHEAD_STEP / (FollowCamEaseMs > 0 ? FollowCamEaseMs : FOLLOW_CAM_EASE_MS_DEFAULT));
        if (FollowCamWorldAnchor AND !FollowCamHoldAngle AND FollowCamWorldReturn > 0 AND !(FollowCamLoan & FOLLOW_CAM_LOAN_YAW))
            keepPan = exp(-sqrt((double)dx * dx + (double)dz * dz) / FollowCamWorldReturn);
    }

    for (ahead = 0; ahead <= FOLLOW_CAM_GROUND_AHEAD_MS; ahead += FOLLOW_CAM_GROUND_AHEAD_STEP) {
        const S32 n = ahead / FOLLOW_CAM_GROUND_AHEAD_STEP;
        S32 pitch = FollowCamHeightPitchFor(VueOffsetX + dx * n, VueOffsetY, VueOffsetZ + dz * n, ptr3d->Y,
                                            AlphaCam, beta, VueDistance, clear);

        if (ahead > FOLLOW_CAM_GROUND_LEAD_MS)
            pitch -= (ahead - FOLLOW_CAM_GROUND_LEAD_MS) * FOLLOW_CAM_GROUND_RATE / 1000;
        if (pitch > need)
            need = pitch;
        pan = (S32)(pan * keepPan);
        beta = (beta + (S32)(FollowCamAngleDiff(FollowCamTargetBetaFor(pan, ptr3d->Beta), beta) * turn)) & 4095;
    }

    return need;
}

/* cam_world_anchor with cam_hold_angle 0: the camera comes back behind the hero
 * as he walks. What pulls is the ground he covered since the last update, so
 * turning on the spot or standing still does not, nor does walking backwards. The pull is the clock ease's exponential with that
 * distance standing for the time, so cam_world_return reads as a time constant
 * does and the camera lands behind him.
 *
 * With cam_world_leash above 0 the camera is on a leash instead and turns toward
 * the way he goes (FollowCamLeashStep), under the same rules. Not on top of the
 * return, which would swing it round while he runs straight at it.
 *
 * Not during the grace after the player moved the camera, nor while a shot's
 * yaw is owed (the loan decides that one), nor across a jump: a teleport, or the
 * seam between two outdoor scenes, which renumbers the world under him. */
static void FollowCamWorldReturnStep(T_OBJ_3D *ptr3d, S32 consecutive) {
    S32 dx = ptr3d->X - FollowCamPrevHeroX;
    S32 dz = ptr3d->Z - FollowCamPrevHeroZ;
    S32 walked;
    S32 pan;

    if (!FollowCamWorldAnchor OR FollowCamHoldAngle OR !consecutive OR FollowCamReengageDelay > 0 OR(FollowCamLoan & FOLLOW_CAM_LOAN_YAW))
        return;
    if (FollowCamWorldLeash <= 0 AND(FollowCamWorldReturn <= 0 OR AddBetaCam == 0))
        return;
    if ((dx < 0 ? -dx : dx) > FOLLOW_CAM_TARGET_JUMP OR(dz < 0 ? -dz : dz) > FOLLOW_CAM_TARGET_JUMP)
        return;

    /* Backing away from his facing does not pull. Anything else does by the
     * ground covered, sliding along a wall included: the player is pushing him
     * forward, and the classic drift counts that too. */
    Rotate(0, 1024, ptr3d->Beta & 4095); /* his facing, 1024 long, in X0/Z0 */
    if (dx * X0 + dz * Z0 < 0)
        return;
    walked = Distance2D(0, 0, dx, dz);
    if (walked <= 0)
        return;

    if (FollowCamWorldLeash > 0) {
        /* From the angle the camera is heading for, not the one on screen, which
         * trails it (cam_ease_ms): what is still owed there would be turned twice. */
        Rotate(0, FOLLOW_CAM_LEASH_VIEW, (AddBetaCam + ptr3d->Beta) & 4095);
        AddBetaCam = (AddBetaCam + FollowCamLeashStep(dx, dz, X0, Z0,
                                                      FollowCamEffectiveDist * 100 / FollowCamWorldLeash,
                                                      &FollowCamWorldReturnCarry)) &
                     4095;
        return;
    }

    pan = AddBetaCam & 4095;
    if (pan > 2048)
        pan -= 4096;
    AddBetaCam = (AddBetaCam + FollowCamEaseStepMs(-pan, walked, FollowCamWorldReturn,
                                                   FOLLOW_CAM_WORLD_RETURN_BRAKE_RATE(FollowCamWorldReturn), &FollowCamWorldReturnCarry)) &
                 4095;
}

/* What a hidden hero has taught the obstruction clearance about the spot he
 * stands on is dropped: he has walked on, or the view was put somewhere else. */
static void FollowCamObstructForgetSpot(void) {
    FollowCamObstructFloor = 0;
    FollowCamObstructClimb = 0;
    FollowCamObstructFailed = -1;
}

/* Per-frame Auto-camera update (exterior). Extracted from the main loop:
 * spring-arm zoom, lazy orbit + pan drift, terrain occlusion
 * clearance, and the manual-override fade. Reads/writes the FollowCam* globals
 * and ListObjet[NumObjFollow]. */
void UpdateFollowCameraExt(void) {
    /* Before anything is read or counted: a frame the shot stays on is one the
     * update does not run on, as in the box. */
    if (FollowCamShotStays())
        return;
    FollowCamHeldCube = -1;

    T_OBJ_3D *ptr3d = &ListObjet[NumObjFollow].Obj;
    S32 manualPan = CheckKey(K_LBRACKET) OR CheckKey(K_RBRACKET);
    S32 heroMoving = (ptr3d->X != FollowCamPrevHeroX OR ptr3d->Z != FollowCamPrevHeroZ);
    /* Read before FollowCamEaseTick moves the clock on: whether the last update
     * was on the previous step with no cut since. */
    S32 consecutive = FollowCamEaseClockRuns AND FollowCamFrame - FollowCamEaseFrame == 1;
    S32 dtMs = FollowCamEaseTick();

    /* Logged in every build, once each time it starts: the Auto camera is about to
     * steer by an object a script put the camera on (CAM_FOLLOW), not by the hero.
     * It aims behind that object's facing like his, so it turns with it; the
     * demo's Otringal ferry circles the camera that way after he has got off.
     * Collected to find where else in the game this happens. */
    {
        static S32 loggedObj = -1;
        static S32 loggedCube = -1;
        if (NumObjFollow != NUM_PERSO) {
            if ((S32)NumObjFollow != loggedObj OR NumCube != loggedCube) {
                Log_Info("[cam] Auto camera follows object %d, not the hero, in cube %d (hero at %d %d)",
                         (int)NumObjFollow, (int)NumCube, (int)ListObjet[NUM_PERSO].Obj.X,
                         (int)ListObjet[NUM_PERSO].Obj.Z);
                loggedObj = NumObjFollow;
                loggedCube = NumCube;
            }
        } else {
            loggedObj = -1;
        }
    }

    /* The first update since a shot was applied: the Auto camera takes the view
     * back, from a shot that held it while the hero stood in its box, or from
     * one that fired once on the step before. Or the first since Center camera. */
    if (FollowCamShotHadView)
        FollowCamBlendFromShown(FollowCamShotMs(), 0);
    else if (FollowCamCentered)
        FollowCamBlendFromShown(FollowCamCentered, FollowCamCenterHold);
    FollowCamShotHadView = FALSE;
    FollowCamCentered = 0;
    FollowCamCenterHold = 0;

    /* First-frame init: sync to current camera state.
                     * FollowCamTargetBeta defaults to 0 but BetaCam starts ~2048
                     * after CameraCenter(1), causing a bogus initial spin. */
    if (FollowCamBaseDist == 0)
        FollowCamBaseDist = FOLLOW_CAM_INITIAL_DIST;
    if (FollowCamEffectiveDist == 0) {
        FollowCamEffectiveDist = FollowCamBaseDist;
        FollowCamTargetBeta = BetaCam;
        FollowCamPrevBaseDist = FollowCamBaseDist;
        FollowCamPrevAlphaCam = AlphaCam;
    }

    if (FollowCamTakesOver) {
        FollowCamTakesOver = FALSE;
        /* A shot that has fired since has lent that pitch already, and gives it back. */
        if (FollowCamOwnAlpha >= 0 AND !(FollowCamLoan & FOLLOW_CAM_LOAN_PITCH))
            AlphaCam = FollowCamOwnAlpha;
        /* What the place needs above it is there at once, as after a door. */
        FollowCamObstructSettle();
    }

    /* --- A scripted shot's loan ---
     * Inert unless cam_zone_return or cam_zone_anchor is on: FollowCamLoan is
     * only ever set by FollowCamLendToShot, which does nothing with both off. */
    if (FollowCamLoan AND !FollowCamZoneReturn AND !FollowCamZoneAnchor)
        FollowCamLoan = 0; /* switched off with a shot still out: keep what it left, as before */

    FollowCamWorldAnchorStep(ptr3d, consecutive);

    if (FollowCamLoan AND !(FollowCamLoan & FOLLOW_CAM_LOAN_RETURNING) AND !FollowCamInShotBox) {
        /* The hero has left the shot's box. A zone that holds the view every
         * frame keeps this update from running at all while he is inside, so for
         * that kind this is the first frame back. */
        if (FollowCamZoneReturn) {
            FollowCamLoan |= FOLLOW_CAM_LOAN_RETURNING;
            /* Start from the angle on screen. The offset adopted when the shot
             * fired was measured against the heading the hero had on that frame;
             * he may have turned any amount under a held shot since, and without
             * this the camera would first swing by that turn and only then begin
             * to come back. */
            if (FollowCamLoan & FOLLOW_CAM_LOAN_YAW) {
                FollowCamAdoptAngle();
                /* And without waiting out a grace left over from a pan made
                 * before the shot. That countdown only runs while the hero
                 * walks, and it stops the camera following its target, so a
                 * player who had orbited a moment before the shot and stopped
                 * outside its box would watch the offset come home on paper
                 * while the camera stayed where the shot left it. */
                FollowCamReengageDelay = 0;
            }
        } else {
            FollowCamLoan = 0; /* anchor only: the shot ends here and nothing is given back */
        }
    }

    if (FollowCamLoan & FOLLOW_CAM_LOAN_RETURNING) {
        /* Runs whether or not the hero is walking, unlike the pan drift below: a
         * hand-back that paused whenever he stopped would leave the camera
         * parked at an angle that is neither the shot nor his own. Both steps
         * move a value the dirty check watches, so the frame is redrawn. */
        S32 div = FollowCamDriftDivisor;
        if (div < 1)
            div = 1; /* console can set 0; never divide by zero */

        if (FollowCamLoan & FOLLOW_CAM_LOAN_YAW) {
            AddBetaCam = FollowCamEasePan(AddBetaCam, FollowCamLentPan, div, FOLLOW_CAM_RETURN_YAW_MIN_STEP);
            if (((AddBetaCam - FollowCamLentPan) & 4095) == 0)
                FollowCamLoan &= ~FOLLOW_CAM_LOAN_YAW;
        }
        if (FollowCamLoan & FOLLOW_CAM_LOAN_PITCH) {
            AlphaCam = FollowCamEasePan(AlphaCam, FollowCamLentAlpha, div, FOLLOW_CAM_RETURN_PITCH_MIN_STEP); /* round the turn: a shot from below is just under a whole one */
            if (AlphaCam == FollowCamLentAlpha)
                FollowCamLoan &= ~FOLLOW_CAM_LOAN_PITCH;
        }
        if (!(FollowCamLoan & (FOLLOW_CAM_LOAN_YAW | FOLLOW_CAM_LOAN_PITCH)))
            FollowCamLoan = 0;
    } else if (FollowCamZoneAnchor AND(FollowCamLoan & FOLLOW_CAM_LOAN_YAW)) {
        /* Still in the box of a shot that fired once: keep its world yaw by
         * re-solving the offset against the hero's facing every frame, so the
         * target the update computes below stays where the shot put it however
         * he turns. */
        AddBetaCam = FollowCamPanForAngle(FollowCamShotBeta, ptr3d->Beta);
    }

    /* --- AddBetaCam drift ---
                     * Auto-recenter the manual pan back to behind the hero while
                     * walking. Disabled when FollowCamHoldAngle (cam_hold_angle,
                     * default on): the camera then holds whatever angle the player
                     * set until the scene changes or they hit Center camera
                     * (both go through CameraCenter(1), which zeroes AddBetaCam),
                     * matching a free third-person camera. */
    if (manualPan) {
        FollowCamReengageDelay = FollowCamReengageFrames;
    } else if (heroMoving) {
        if (FollowCamReengageDelay > 0) {
            FollowCamReengageDelay--;
        } else if (!FollowCamHoldAngle AND !FollowCamWorldAnchor AND AddBetaCam != 0 AND !(FollowCamLoan & FOLLOW_CAM_LOAN_YAW)) {
            /* Not while a shot's yaw is still owed: the offset then is the
             * shot's rather than a pan the player made, and what happens to it
             * is the loan's to decide above. Nor with the world anchor on:
             * this drift is paced by the frame, and the anchor's way back,
             * below, by the distance walked. */
            S32 drift = AddBetaCam;
            if (drift > 2048)
                drift -= 4096;
            S32 driftDiv = FollowCamDriftDivisor;
            if (driftDiv < 1)
                driftDiv = 1; /* console can set 0; never divide by zero */
            S32 step = drift / driftDiv;
            if (step > 0 AND step < FOLLOW_CAM_DRIFT_MIN_STEP)
                step = FOLLOW_CAM_DRIFT_MIN_STEP;
            if (step<0 AND step> - FOLLOW_CAM_DRIFT_MIN_STEP)
                step = -FOLLOW_CAM_DRIFT_MIN_STEP;
            if (drift > FOLLOW_CAM_DRIFT_THRESHOLD OR drift < -FOLLOW_CAM_DRIFT_THRESHOLD)
                AddBetaCam = (AddBetaCam - step) & 4095;
            else
                AddBetaCam = 0;
        }
    }
    if (!manualPan)
        FollowCamWorldReturnStep(ptr3d, consecutive);

    /* --- Dirty check ---
                     * Triggers on position, facing, pan, or pending BetaCam
                     * catchup.  Hero Beta IS included: the camera always lazily
                     * orbits behind the hero whether running, turning in place,
                     * or standing.  Smoothness comes from the lerp speed, not
                     * from skipping updates. */
    S32 catchupDiff = FollowCamAngleDiff(FollowCamTargetBeta, BetaCam);

    /* cam_pitch_zoom: the arm gets where the pitch wants it while the hero stands
     * still, and after the setting is switched off, back to the player's zoom. The
     * view gets the arm's length as well: Center camera leaves it at the preset's,
     * which is not the distance of that pitch. With the setting never on, the arm
     * has no say in the dirty check. */
    S32 wantDist = FollowCamWantedDist();
    S32 armOwed;

    if (FollowCamPitchZoom)
        FollowCamArmPitched = TRUE;
    else if (FollowCamEffectiveDist == wantDist)
        FollowCamArmPitched = FALSE;
    armOwed = FollowCamArmPitched AND(FollowCamEffectiveDist != wantDist OR VueDistance != FollowCamEffectiveDist);

    if (FollowCamNeedsUpdate(ptr3d, catchupDiff) OR armOwed) {
        /* Manual-override fade: a manual nudge set FollowCamManualHold
                         * (EXTFUNC), which takes the margin cam_ground keeps over a
                         * hill down to 0, so the player can look as low past it as it
                         * lets him; it eases back to full as the hold counts down.
                         * 100 (all of it) when no hold. */
        if (FollowCamManualHold > 0)
            FollowCamManualHold--;
        /* The settings row bounds every writer, the console included; this clamp
         * stays beside the arithmetic because both bounds are load-bearing here
         * rather than tidiness: the hold counter is seeded from the frame count,
         * so an unbounded cam_manual_hold makes
         * `hold * 100` leave S32, and the negative product that follows gives
         * the whole margin exactly when the player has asked for none. */
        S32 holdFrames = FollowCamManualHoldFrames;
        if (holdFrames > FOLLOW_CAM_MANUAL_HOLD_MAX)
            holdFrames = FOLLOW_CAM_MANUAL_HOLD_MAX;
        S32 hold = FollowCamManualHold;
        if (hold > holdFrames)
            hold = holdFrames;
        S32 autoFactor = 100;
        if (holdFrames > 0)
            autoFactor = 100 - hold * 100 / holdFrames;
        if (autoFactor < 0)
            autoFactor = 0;
        if (autoFactor > 100)
            autoFactor = 100;

        /* Use the camera's current angle for the forward lean,
                         * not the hero's facing.  This keeps the orbit center
                         * stable when the hero turns in place; the lean point
                         * drifts smoothly as BetaCam lerps toward the target,
                         * instead of snapping with the hero's Beta. */
        S32 leanBeta = (2048 - BetaCam) & 4095;
        Rotate(0, DISTANCE_VISEE, leanBeta);

        VueOffsetX = ptr3d->X + X0;
        VueOffsetY = ptr3d->Y;
        VueOffsetZ = ptr3d->Z + Z0;

        FollowCamEaseLookAt(dtMs);

        StartXCube = VueOffsetX / SIZE_BRICK_XZ;
        StartYCube = VueOffsetY / SIZE_BRICK_Y;
        StartZCube = VueOffsetZ / SIZE_BRICK_XZ;

        /* Rotation lag with distance-based inertia.
                         * The camera always tracks "behind the hero".  The lerp
                         * divisor scales with the spring arm length: closer camera
                         * (arm shortened near terrain) → tighter follow; full
                         * distance → lazy, cinematic drift.  Floor at divisor/3
                         * to avoid jitter when very close. */
        FollowCamTargetBeta = FollowCamTargetBetaFor(AddBetaCam, ptr3d->Beta);

        if (manualPan) {
            BetaCam = FollowCamTargetBeta;
        } else if (ManualCameraOrbitActive OR FollowCamReengageDelay == 0) {
            S32 diff = FollowCamAngleDiff(FollowCamTargetBeta, BetaCam);

            if (FollowCamEaseMs > 0 AND !ManualCameraOrbitActive) {
                /* cam_ease_ms: the same inertia, as a time constant and paced
                 * by the clock, so the camera comes round in the same time at
                 * any frame rate. It lands on the target by itself, so there is
                 * no snap to finish it. An orbit the player is driving keeps
                 * the tight per-frame lerp below: that one smooths a device,
                 * frame by frame, and is tuned as such. */
                S32 tau = (S32)((S64)FollowCamEaseMs * FollowCamEffectiveDist / wantDist);

                if (tau < FollowCamEaseMs / 3)
                    tau = FollowCamEaseMs / 3;
                BetaCam = (BetaCam + FollowCamEaseStepMs(diff, dtMs, tau, FOLLOW_CAM_ROT_BRAKE_RATE, &FollowCamYawCarry)) & 4095;
            } else if (diff > FOLLOW_CAM_ROT_THRESHOLD OR diff < -FOLLOW_CAM_ROT_THRESHOLD) {
                /* Manual orbit (mouse/stick): tight lerp for responsive feel.
                                 * Auto-follow: distance-scaled inertia for cinematic drift. */
                S32 dynamicDiv;
                if (ManualCameraOrbitActive) {
                    dynamicDiv = ManualCameraSmoothing;
                } else {
                    dynamicDiv = FOLLOW_CAM_ROT_DIVISOR * FollowCamEffectiveDist / wantDist;
                    if (dynamicDiv < FOLLOW_CAM_ROT_DIVISOR / 3)
                        dynamicDiv = FOLLOW_CAM_ROT_DIVISOR / 3;
                }
                /* The minimum step is what stops integer division truncating to zero
                 * a few units short of the target, where the camera would neither
                 * step nor snap: it would sit off target for ever with the dirty
                 * check firing and the exterior re-rendering every idle frame. */
                S32 step = FollowCamRotStep(diff, dynamicDiv, FOLLOW_CAM_ROT_MIN_STEP);
                BetaCam = (BetaCam + step) & 4095;
            } else {
                BetaCam = FollowCamTargetBeta;
            }
        }

        /* --- Zoom distance: converge FollowCamEffectiveDist toward
                         * FollowCamBaseDist (numpad * /).  VueDistance must match
                         * FollowCamEffectiveDist before CameraCenter(3) so terrain
                         * render (AffGrilleExt) stays consistent. */
        if (!CameraZone) {
            if (FollowCamPitchZoom AND consecutive) {
                FollowCamEffectiveDist += FollowCamEaseStepMs(wantDist - FollowCamEffectiveDist, dtMs, FOLLOW_CAM_PITCH_ZOOM_EASE_MS,
                                                              FOLLOW_CAM_PITCH_ZOOM_BRAKE_RATE, &FollowCamArmCarry);
            } else if (FollowCamPitchZoom) {
                /* The view was cut, or someone else had it until now (Center
                 * camera, a load, a shot): the arm is where the pitch puts it
                 * from the first frame. */
                FollowCamEffectiveDist = wantDist;
            } else if (FollowCamEffectiveDist < FollowCamBaseDist) {
                FollowCamEffectiveDist += FOLLOW_CAM_SPRING_RECOVER;
                if (FollowCamEffectiveDist > FollowCamBaseDist)
                    FollowCamEffectiveDist = FollowCamBaseDist;
            } else if (FollowCamEffectiveDist > FollowCamBaseDist) {
                FollowCamEffectiveDist -= FOLLOW_CAM_SPRING_RECOVER;
                if (FollowCamEffectiveDist < FollowCamBaseDist)
                    FollowCamEffectiveDist = FollowCamBaseDist;
            }

            S32 saveAlphaCam = AlphaCam;
            VueDistance = FollowCamEffectiveDist;

            /* Obstruction clearance (cam_obstruct). The search says how steep
             * the view would have to be to clear what stands between the eye
             * and the hero. What that is above the player's own pitch is
             * carried as an extra that eases toward it each update, up and
             * down, so there is never a pitch to give back. What the ground
             * needs (cam_ground) is part of the same extra: two that eased
             * side by side would add up to more than either asks for.
             *
             * The extra is not written into AlphaCam here. The scene render
             * sets the camera again from AlphaCam before it draws, so a pitch
             * changed for this update's CameraCenter and put back after it
             * never reaches the frame. CameraCenter and the render add
             * FollowCamRenderExtraPitch() themselves. For the same reason it
             * is measured from the player's own pitch and not from the one the
             * recompose has just steepened.
             *
             * In the box of a shot that has fired the place is the author's to
             * judge, as it is for the classic camera, which never searches
             * inside a zone, and the shot is shown as written. */
            if (FollowCamClears()) {
                S32 composedAlpha = AlphaCam;

                AlphaCam = saveAlphaCam;

                /* A floor learnt from a hidden hero is about the spot he was
                 * hidden at. Once he has walked on, or the view has been cut
                 * to somewhere else, the search has the say again. */
                if (FollowCamObstructFloor OR FollowCamObstructFailed >= 0) {
                    S32 dx = ptr3d->X - FollowCamObstructFloorX;
                    S32 dz = ptr3d->Z - FollowCamObstructFloorZ;

                    if (FollowCamObstructSnap OR dx > FOLLOW_CAM_OBSTRUCT_FLOOR_REACH OR dx<-FOLLOW_CAM_OBSTRUCT_FLOOR_REACH OR dz> FOLLOW_CAM_OBSTRUCT_FLOOR_REACH OR dz < -FOLLOW_CAM_OBSTRUCT_FLOOR_REACH)
                        FollowCamObstructForgetSpot();
                }

                {
                    /* In the box of a shot that has fired the search is not
                     * asked: the place is the author's to judge there, as it is
                     * for the classic camera, which never searches inside a
                     * zone. A hero drawn hidden is still answered, through the
                     * floor, or he would stay hidden with the recentre stood
                     * down and nothing in its place. */
                    FollowCamObstructAsk = FollowCamInShotBox ? 0 : FollowCamNeededPitch(ptr3d) - AlphaCam;
                    /* Nor is an answer taken again that has just been given
                     * here in full and did not show him. */
                    if (FollowCamObstructAsk < 0 OR FollowCamObstructAsk <= FollowCamObstructFailed)
                        FollowCamObstructAsk = 0;
                    FollowCamObstructTarget = FollowCamObstructAsk;
                    if (FollowCamObstructTarget < FollowCamObstructFloor)
                        FollowCamObstructTarget = FollowCamObstructFloor;
                    if (AlphaCam + FollowCamObstructTarget > FOLLOW_CAM_OBSTRUCT_PITCH_MAX)
                        FollowCamObstructTarget = FOLLOW_CAM_OBSTRUCT_PITCH_MAX - AlphaCam;
                    if (!FollowCamObstruct)
                        FollowCamObstructTarget = 0; /* cam_ground alone: the ground has all the say */
                    if (FollowCamGround AND !FollowCamInShotBox) {
                        /* Whatever else the extra is for, the view stays out of
                         * the ground. A shot's box has cam_zone_height for that. */
                        S32 ground = FollowCamGroundPitch(ptr3d, consecutive, FollowCamGroundClearance * autoFactor / 100) - AlphaCam;

                        if (ground > FollowCamObstructTarget)
                            FollowCamObstructTarget = ground;
                    }
                    if (FollowCamObstructTarget < 0)
                        FollowCamObstructTarget = 0;

                    /* Where looking down harder has failed, less may do: under
                     * a roof a tilt steeper than the preset is what hides him.
                     * The preset is as low as this goes. */
                    if (FollowCamObstructFailed >= 0 AND FollowCamObstructTarget == 0 AND AlphaCam > DefAlphaCam[VueCamera] AND AlphaCam <= FOLLOW_CAM_OBSTRUCT_PITCH_MAX)
                        FollowCamObstructTarget = DefAlphaCam[VueCamera] - AlphaCam;

                    if (FollowCamObstructSnap) {
                        FollowCamObstructExtra = FollowCamObstructTarget;
                    } else if (FollowCamObstructHurrying == 2) {
                        /* Hidden with the search silent: the floor was raised a
                         * step and the extra goes up by that step, at once. Eased
                         * like the rest it would creep at a tenth of the step and
                         * leave him hidden for a second. */
                        FollowCamObstructExtra += FOLLOW_CAM_OBSTRUCT_HIDDEN_STEP;
                        if (FollowCamObstructExtra > FollowCamObstructTarget)
                            FollowCamObstructExtra = FollowCamObstructTarget;
                    } else {
                        S32 div = FOLLOW_CAM_OBSTRUCT_EASE;

                        if (FollowCamObstructHurrying) {
                            /* The console sets a cvar without the config's range
                             * check. Below 1 there is nothing to divide by, and
                             * past the ordinary ease a hidden hero would slow the
                             * camera down. */
                            div = FollowCamObstructHurryDivisor;
                            if (div < 1)
                                div = 1;
                            if (div > FOLLOW_CAM_OBSTRUCT_EASE)
                                div = FOLLOW_CAM_OBSTRUCT_EASE;
                        }
                        FollowCamObstructExtra = FollowCamEaseValue(FollowCamObstructExtra, FollowCamObstructTarget,
                                                                    div, FOLLOW_CAM_OBSTRUCT_MIN_STEP);
                    }
                }
                FollowCamObstructSnap = FALSE;
                FollowCamObstructHurrying = FALSE;
                AlphaCam = composedAlpha;
            } else {
                FollowCamObstructExtra = 0;
                FollowCamObstructTarget = 0;
                FollowCamObstructForgetSpot();
                FollowCamObstructSnap = FALSE;
                FollowCamObstructHurrying = FALSE;
            }

            CameraCenter(3);
            AlphaCam = saveAlphaCam;

        } else {
            VueDistance = FollowCamEffectiveDist;
            CameraCenter(3);
        }

        FirstTime = AFF_ALL_FLIP;
        KeepImpactRain = TRUE;

        FollowCamPrevHeroX = ptr3d->X;
        FollowCamPrevHeroY = ptr3d->Y;
        FollowCamPrevHeroZ = ptr3d->Z;
        FollowCamPrevHeroBeta = ptr3d->Beta;
        FollowCamPrevAddBeta = AddBetaCam;
        FollowCamPrevBaseDist = FollowCamBaseDist;
        FollowCamPrevAlphaCam = AlphaCam;
    }
}

/* Arriving in an outdoor scene, for cam_scene_carry. ChangeCube calls this in
 * place of its own CameraCenter, once the hero stands where the new scene puts
 * him.
 *
 * What it replaces does one of two things to the Auto camera. An ordered change
 * (a script's, the console's) takes CameraCenter(1), which zeroes the pan and
 * puts the pitch back to the preset: the angle and the tilt the player had set
 * are gone. A door out of an interior takes CameraCenter(0), which leaves
 * BetaCam where the last outdoor scene left it and runs the classic obstruction
 * search once. The hero walked in facing the door and walks out facing away
 * from it, so the update finds the camera half a turn from its target and
 * spends two seconds swinging round him. And the search, finding the building he
 * has just left behind the camera, rewrites AlphaCam to look down over it. The
 * classic camera gives that pitch back at its next off-screen recentre; the Auto
 * camera has no such recentre and keeps it as though the player had chosen it.
 *
 * Here the pitch is left alone, since it is the player's. The pan is his too
 * for as long as he stays outdoors, so it holds from one outdoor scene to the
 * next. Coming out of an interior it goes home: it was set for a view he left
 * at the door on his way in, and held through a building it turns the camera
 * to his side or his face as he steps out. The camera is then placed behind
 * the hero at whatever pan that leaves, with the lerp's target on it, so
 * nothing is owed. There is no obstruction search: the update's eased clearance
 * takes over on this same frame.
 *
 * That clearance knows terrain and not decor. Where the place behind the hero
 * is inside the building he has just left, he is drawn fully hidden on the
 * arrival frame and the hidden-hero recentre in AffOneObject fires, as it would
 * anywhere else, leaving the same lasting pitch the door used to. That is the
 * Auto camera's missing decor clearance, not the scene change.
 *
 * Walking across the seam between two outdoor scenes does not come through
 * here. Nothing about the camera changes there and nothing should
 * (FollowCamWalkIntoScene). */
S32 FollowCamCarryIntoScene(void) {
    T_OBJ_3D *ptr3d = &ListObjet[NumObjFollow].Obj;

    /* Nor in a cutscene: a scene change in the middle of one is the script's,
     * and gets the centring it was written against. */
    if (!FollowCamSceneCarry OR !FollowCamera OR CubeMode != CUBE_EXTERIEUR OR FlagLoadGame OR CinemaMode)
        return FALSE;

    /* Latched state describes the scene just left. CameraCenter(1) and (2) drop
     * an orbit in flight for the same reason, and a re-engage countdown left
     * running would keep the camera from following the hero's first turn here. */
    FollowCamForgetManualGesture();
    FollowCamReengageDelay = 0;

    /* LastCubeMode is still the scene just left: ChangeCube sets it on the way
     * in and nothing touches it until the next change. */
    if (LastCubeMode != CUBE_EXTERIEUR)
        AddBetaCam = 0;

    /* The pitch that goes into the new scene is the camera's own. What AlphaCam
     * holds may be a shot's, or the obstruction search's answer for a place the
     * hero has now left, and neither was the player's to carry. */
    if (FollowCamOwnPitch() >= 0)
        AlphaCam = FollowCamOwnPitch();

    Rotate(0, DISTANCE_VISEE, (AddBetaCam + ptr3d->Beta) & 4095);

    VueOffsetX = ptr3d->X + X0;
    VueOffsetY = ptr3d->Y;
    VueOffsetZ = ptr3d->Z + Z0;

    StartXCube = VueOffsetX / SIZE_BRICK_XZ;
    StartYCube = VueOffsetY / SIZE_BRICK_Y;
    StartZCube = VueOffsetZ / SIZE_BRICK_XZ;

    BetaCam = FollowCamTargetBetaFor(AddBetaCam, ptr3d->Beta);
    FollowCamSyncTarget();

    CameraCenter(3);

    /* An arrival is a cut, so the obstruction clearance starts at what this
     * place needs. */
    FollowCamObstructSettle();

    /* Have the update run on this frame whatever the hero's new position
     * happens to be, so the arm length and the clearance are its own. */
    FollowCamPrevAlphaCam = -1;

    return TRUE;
}

/* The seam between two outdoor scenes. Nothing fades there: what the frame last
 * showed is still on screen, and the next scene draws the same ground. It is no
 * cut, then, for a shot that fires on arrival, one given back there or a blend
 * under way. But each scene counts its units from its own corner, so the views
 * kept from the scene before are moved by the step between the two squares.
 *
 * FALSE, with nothing moved, where the picture does not carry over: another
 * island, a square that is not next door, a fade (the horizon switched off, or
 * a script's), and whatever takes the view off the Auto camera. */
static S32 FollowCamMoveOverSeam(void) {
    S32 stepX = FollowCamShownMapX - CurrentCubeX;
    S32 stepY = FollowCamShownMapY - CurrentCubeY;

    if (!FollowCamBlendApplies() OR !FollowCamShownLive OR FlagLoadGame OR FlagFade)
        return FALSE;
    if (Island != FollowCamShownIsland OR abs(stepX) + abs(stepY) != 1)
        return FALSE;

    FollowCamShown.X += stepX * SIZE_CUBE_X * SIZE_BRICK_XZ;
    FollowCamShown.Z += stepY * SIZE_CUBE_Z * SIZE_BRICK_XZ;
    FollowCamBlendFrom.X += stepX * SIZE_CUBE_X * SIZE_BRICK_XZ;
    FollowCamBlendFrom.Z += stepY * SIZE_CUBE_Z * SIZE_BRICK_XZ;
    FollowCamShownCube = NumCube;
    return TRUE;
}

void FollowCamWalkIntoScene(void) {
    S32 sameWalk = FollowCamMoveOverSeam();
    T_FOLLOW_CAM_VIEW onScreen = FollowCamShown;

    if (!sameWalk)
        FollowCamBlendCut();

    CameraCenter(0);

    /* No frame is drawn from that centring: the view on screen is still the one
     * from before the seam. */
    if (sameWalk)
        FollowCamShown = onScreen;
}

/* The two entry points below are the assignments the main loop used to make
 * into this file's statics, named for the moments that need them. */

void FollowCamResetToView(void) {
    FollowCamBaseDist = FOLLOW_CAM_INITIAL_DIST;
    FollowCamEffectiveDist = FollowCamBaseDist;
    FollowCamSyncTarget();
    FollowCamReengageDelay = 0;
    FollowCamPrevBaseDist = FollowCamBaseDist;
    FollowCamPrevAlphaCam = AlphaCam;
    FollowCamObstructExtra = 0;
    FollowCamObstructTarget = 0;
    FollowCamObstructForgetSpot();
    FollowCamObstructSettle();
}

S32 FollowCamCanRelease(void) {
    return FollowCamZoneRelease AND FollowCamBlendApplies() AND FollowCamInShotBox;
}

S32 FollowCamShotReleased(S32 flags) {
    return FollowCamZoneRelease AND FollowCamBlendApplies() AND(flags & ZONE_ACTIVE) AND(flags & ZONE_RELEASED);
}

/* Every shot that has fired and whose box he is still in gives the view back, and
 * the Auto camera has it from here on. */
static void FollowCamReleaseShot(void) {
    T_ZONE *ptrz = ListZone;
    S32 n;

    for (n = 0; n < NbZones; n++, ptrz++) {
        if (ptrz->Type == 1 AND(ptrz->Info7 & ZONE_ACTIVE))
            ptrz->Info7 |= ZONE_RELEASED;
    }
    CameraZone = FALSE;
    FollowCamInShotBox = FALSE;

    /* What the mouse did while the shot had the view moved nothing. Left to add
     * up, it would turn the camera away on the first update. */
    ManageMouse();
    ConsumeMouseWheelY();
}

void FollowCamCenterView(S32 zoom) {
    T_FOLLOW_CAM_VIEW onScreen = FollowCamShown;
    /* The mouse's button asks again on every step it is down: that is one blend,
     * which goes on, and not one started over on each. Nor does it release a shot
     * he only walks into with the button down. */
    S32 held = (FollowCamFrame - FollowCamCenteredFrame <= 1);
    S32 goesOn = held AND FollowCamBlendOn;
    S32 release = !held AND FollowCamCanRelease();
    S32 ms = held ? FollowCamCentered : FollowCamCenterBlendMs;
    S32 hold = held ? FollowCamCenterHold : 0;

    FollowCamCenteredFrame = FollowCamFrame;
    if (release) {
        FollowCamReleaseShot();
        /* A shot glides out, whether or not Center camera is a cut elsewhere. */
        if (ms <= 0)
            ms = FollowCamShotBlendMs;
        /* It stays a moment first, so that what it shows is not taken away at
         * once. One still on its way in is let go where it is. */
        if (!FollowCamBlendOn)
            hold = FOLLOW_CAM_RELEASE_HOLD_MS;
    } else if (CameraZone) {
        return;
    }
    if (!FollowCamBlendable(ms))
        ms = 0;

    CameraCenter(1);
    if (zoom)
        FollowCamResetToView();
    if (release)
        FollowCamPrevAlphaCam = -1; /* have the update run if nothing else asks for one: the distance is the classic preset here */

    if (!goesOn AND ms <= 0)
        return;

    /* That was a cut, and it has noted the new view as the one shown. No frame
     * has drawn it: the view on screen is still the one from before, for the
     * blend and for a shot that takes the view later in this step.
     *
     * The blend itself starts on the update. The key is read between two
     * simulation steps, on the frame's clock, which may be ahead of the step's:
     * a blend started on it would be over before it began. */
    FollowCamShown = onScreen;
    FollowCamCutThisStep = FALSE;
    FollowCamBlendOn = goesOn;
    FollowCamCentered = ms;
    FollowCamCenterHold = hold;
}

void FollowCamNoteHidden(S32 what) {
    FollowCamBlendLost = TRUE;
    if (what > FollowCamHiddenSeen)
        FollowCamHiddenSeen = what;
}

/* The Auto camera has the view outdoors, and no cutscene runs. */
static S32 FollowCamHasOutdoors(void) {
    return FollowCamera AND CubeMode == CUBE_EXTERIEUR AND !CinemaMode;
}

S32 FollowCamObstructOwnsSearch(void) {
    /* Not in a cutscene: its re-aims and scene changes are the script's, and
     * they get the search they were written against. */
    return FollowCamObstruct AND FollowCamHasOutdoors();
}

S32 FollowCamSeesPast(void) {
    return FollowCamSeePast AND FollowCamObstructOwnsSearch() AND NearScenery_ShowsHero();
}

void FollowCamObstructShotFired(void) {
    /* A shot starts as written. Whatever tilt the last view needed, and any
     * floor a hidden hero taught it, belonged to that view. */
    FollowCamObstructExtra = 0;
    FollowCamObstructTarget = 0;
    FollowCamObstructForgetSpot();
}

S32 FollowCamRenderExtraPitch(void) {
    /* Not on a frame a zone holds the view, nor in a cutscene: both set the
     * pitch they mean, and the follow update that keeps the extra current does
     * not run in either. */
    if (!FollowCamClears() OR !FollowCamHasOutdoors() OR CameraZone)
        return 0;

    return FollowCamObstructExtra;
}

void FollowCamSetView(void) {
    T_FOLLOW_CAM_VIEW v;

    FollowCamScenePlaced = FALSE; /* a view set from here on is the one to draw */

    if (!FollowCamBlendApplies()) {
        FollowCamBlendOn = FALSE;
        FollowCamShownLive = FALSE;
        FollowCamHeightLift = 0;
        FollowCamHeightPitch = 0;
        SetFollowCamera(VueOffsetX, VueOffsetY, VueOffsetZ,
                        AlphaCam + FollowCamRenderExtraPitch(), BetaCam, GammaCam,
                        VueDistance);
        return;
    }

    if (FollowCamBlendOn AND FollowCamBlendWeightNow() >= 1000)
        FollowCamBlendOn = FALSE;

    /* A recentre, Center camera or a load in this step is a cut too (FollowCamBlendCut). */
    FollowCamHeightStep(!FollowCamShownLive OR FollowCamShownCube != NumCube OR FollowCamCutThisStep);
    if (FollowCamBlendOn AND FollowCamObstruct)
        FollowCamBlendRiseStep();
    FollowCamShownView(&v);
    SetFollowCamera(v.X, v.Y, v.Z, v.Alpha, v.Beta, v.Gamma, v.Dist);

    /* The first view of a scene, or the first since something else had the
     * view, follows a cut, whoever made it. */
    if (!FollowCamShownLive OR FollowCamShownCube != NumCube)
        FollowCamCutThisStep = TRUE;

    FollowCamShown = v;
    FollowCamShownCube = NumCube;
    FollowCamShownIsland = Island;
    FollowCamShownMapX = CurrentCubeX;
    FollowCamShownMapY = CurrentCubeY;
    FollowCamShownLive = TRUE;
}

/* A step of the view longer than this, in world units or in angle units, is not one the camera
 * travelled: 4000 units and 45 degrees in 16 ms. */
#define FOLLOW_CAM_BETWEEN_JUMP 1000
#define FOLLOW_CAM_BETWEEN_TURN 512

static void view_set(const T_FOLLOW_CAM_VIEW *v) {
    SetFollowCamera(v->X, v->Y, v->Z, v->Alpha, v->Beta, v->Gamma, v->Dist);
}

static S32 view_same(const T_FOLLOW_CAM_VIEW *a, const T_FOLLOW_CAM_VIEW *b) {
    return a->X == b->X AND a->Y == b->Y AND a->Z == b->Z AND a->Alpha == b->Alpha AND a->Beta == b->Beta AND a->Gamma == b->Gamma AND a->Dist == b->Dist;
}

static S32 view_far(S32 from, S32 to, S32 reach) {
    return to - from > reach OR from - to > reach;
}

static S32 view_jumped(const T_FOLLOW_CAM_VIEW *a, const T_FOLLOW_CAM_VIEW *b) {
    return view_far(a->X, b->X, FOLLOW_CAM_BETWEEN_JUMP) OR view_far(a->Y, b->Y, FOLLOW_CAM_BETWEEN_JUMP)
        OR view_far(a->Z, b->Z, FOLLOW_CAM_BETWEEN_JUMP) OR view_far(a->Dist, b->Dist, FOLLOW_CAM_BETWEEN_JUMP)
            OR view_far(0, FollowCamAngleDiff(a->Alpha & 4095, b->Alpha & 4095), FOLLOW_CAM_BETWEEN_TURN)
                OR view_far(0, FollowCamAngleDiff(a->Beta & 4095, b->Beta & 4095), FOLLOW_CAM_BETWEEN_TURN)
                    OR view_far(0, FollowCamAngleDiff(a->Gamma & 4095, b->Gamma & 4095), FOLLOW_CAM_BETWEEN_TURN);
}

/* FollowCamShown is the view this scene is shown with, outdoors by the Auto camera. */
static S32 view_live(void) {
    return FollowCamBlendApplies() AND FollowCamShownLive AND FollowCamShownCube == NumCube;
}

void FollowCamBetweenStep(S32 cut) {
    if (!view_live()) {
        FollowCamStepKnown = FALSE;
        FollowCamStepMoved = FALSE;
        return;
    }

    FollowCamStepPrev = FollowCamStepCur;
    /* A frame may run more than one step and shows the view of the last: the ones before it are read
     * here. A step that asked for no redraw left the view where it was. */
    if (FirstTime == AFF_ALL_FLIP)
        FollowCamShownView(&FollowCamStepCur);

    /* One movement: the Auto camera's update ran on this step and the one before it, or a blend into
     * or out of a shot is on. Everything else that moves the view is a cut. */
    FollowCamStepMoved = FollowCamStepKnown AND !cut AND !FollowCamCutThisStep AND(FollowCamEaseDt > 0 OR FollowCamBlendOn)
        AND !view_jumped(&FollowCamStepPrev, &FollowCamStepCur);
}

/* FollowCamBetweenPlace outdoors. */
static S32 view_place(U32 num, U32 den, S32 redraw) {
    if (redraw)
        FollowCamSetView(); /* what this frame's AffGrilleExt would do */

    if (view_live()) {
        FollowCamStepCur = FollowCamShown;
        FollowCamStepKnown = TRUE;
    } else {
        FollowCamStepKnown = FALSE;
        FollowCamStepMoved = FALSE;
        /* The classic camera's view, or a cutscene's: the globals', which FollowCamSetView set. With no
         * redraw asked for, what is left to do is to bring the ground back to the view the camera has. */
        if (redraw OR !FollowCamSceneApart)
            return redraw;
    }

    T_FOLLOW_CAM_VIEW v = FollowCamShown;

    if (FollowCamStepMoved) {
        v.X = Render_LerpCoord(FollowCamStepPrev.X, v.X, num, den);
        v.Y = Render_LerpCoord(FollowCamStepPrev.Y, v.Y, num, den);
        v.Z = Render_LerpCoord(FollowCamStepPrev.Z, v.Z, num, den);
        v.Alpha = Render_LerpAngle(FollowCamStepPrev.Alpha, v.Alpha, num, den);
        v.Beta = Render_LerpAngle(FollowCamStepPrev.Beta, v.Beta, num, den);
        v.Gamma = Render_LerpAngle(FollowCamStepPrev.Gamma, v.Gamma, num, den);
        v.Dist = Render_LerpCoord(FollowCamStepPrev.Dist, v.Dist, num, den);
    }

    if (!redraw AND view_same(&v, FollowCamSceneApart ? &FollowCamSceneView : &FollowCamShown))
        return FALSE;

    FollowCamSceneView = v;
    FollowCamScenePlaced = TRUE;
    return TRUE;
}

void FollowCamSetSceneView(void) {
    if (!FollowCamScenePlaced) {
        FollowCamSetView();
        FollowCamSceneApart = FALSE;
        return;
    }
    view_set(&FollowCamSceneView);
    FollowCamSceneApart = !view_same(&FollowCamSceneView, &FollowCamShown);
}

void FollowCamSceneAgain(void) {
    FollowCamScenePlaced = FollowCamSceneApart;
}

void FollowCamBetweenDone(void) {
    FollowCamScenePlaced = FALSE;
}

void FollowCamBetweenHold(void) {
    FollowCamStepMoved = FALSE;
}

void FollowCamBetweenReset(void) {
    FollowCamStepKnown = FALSE;
    FollowCamStepMoved = FALSE;
    FollowCamSceneApart = FALSE;
    FollowCamScenePlaced = FALSE;
    FollowCamIsoApartX = 0;
    FollowCamIsoApartY = 0;
}

void FollowCamApplyShownView(void) {
    /* A 3D icon drawn by AffScene itself: back to the view the rest of the frame has. */
    if (FollowCamSceneDepth > 0 AND FollowCamSceneApart AND CubeMode == CUBE_EXTERIEUR) {
        view_set(&FollowCamSceneView);
        return;
    }

    if (FollowCamBlendApplies() AND FollowCamShownLive AND FollowCamShownCube == NumCube) {
        SetFollowCamera(FollowCamShown.X, FollowCamShown.Y, FollowCamShown.Z,
                        FollowCamShown.Alpha, FollowCamShown.Beta, FollowCamShown.Gamma,
                        FollowCamShown.Dist);
        return;
    }

    SetFollowCamera(VueOffsetX, VueOffsetY, VueOffsetZ,
                    AlphaCam + FollowCamRenderExtraPitch(), BetaCam, GammaCam,
                    VueDistance);
}

void FollowCamShotTookView(void) {
    FollowCamBlendFromShown(FollowCamShotMs(), 0);
    FollowCamShotHadView = TRUE;
}

void FollowCamShotAtOnce(void) {
    FollowCamHeldCube = -1; /* a sign's shot is over with its message */
    FollowCamBlendOn = FALSE;
    /* The sign is read in one step's zone check, and its shot is given back in the
     * next step: to a zone's shot in the zone check, or to the Auto camera in its
     * update. By that update FollowCamNoteFrame has counted twice. */
    FollowCamSignUntil = FollowCamFrame + 2;
}

S32 FollowCamSignGlides(void) {
    S32 glides = FollowCamTextGlide AND FollowCamBlendOn;

    if (!glides) {
        FollowCamShotAtOnce();
        return FALSE;
    }
    FollowCamHeldCube = -1;
    FollowCamSignUntil = FollowCamFrame + 2;
    return TRUE;
}

void FollowCamApplyGlobalView(void) {
    T_FOLLOW_CAM_VIEW v;

    FollowCamGlobalView(&v);
    SetFollowCamera(v.X, v.Y, v.Z, v.Alpha, v.Beta, v.Gamma, v.Dist);
}

S32 FollowCamBlendElapsed(void) {
    return (S32)(TimerRefHR - FollowCamBlendStart);
}

void FollowCamBlendGoOnFrom(S32 elapsed) {
    FollowCamBlendStart = TimerRefHR - elapsed;
    FollowCamBlendRiseTime = TimerRefHR;
}

S32 FollowCamBlending(void) {
    return FollowCamBlendOn;
}

void FollowCamObstructSettle(void) {
    /* Nothing to settle with the setting off, and a flag raised then would keep
     * the dirty check true until an update came along to clear it. */
    if (FollowCamClears())
        FollowCamObstructSnap = TRUE;
}

/* The hidden-hero recentre, eased. The camera comes round behind him as it does
 * when he turns, which is where the classic recentre would have cut to; the
 * pitch and the zoom are left as the player has them. */
static void FollowCamTurnBehind(void) {
    AddBetaCam = 0;
    FollowCamWorldAnchorRebase();
    FollowCamPlayerTook(TRUE, FALSE); /* a yaw a shot still owes would pull it away again */
    FollowCamReengageDelay = 0;
}

void FollowCamObstructSeen(void) {
    /* As far as a climb went, it did show him, and the next one starts afresh. */
    FollowCamObstructClimb = 0;
    FollowCamLost = FALSE;
}

S32 FollowCamObstructHidden(void) {
    /* A shot that hides him out of its box does not stay: the update has to run
     * for the view to be raised over what is in the way. */
    FollowCamHeldCube = -1;

    T_OBJ_3D *ptr3d = &ListObjet[NumObjFollow].Obj;

    /* A shot may leave a pitch from below, which counts as past straight down:
     * there is no climb from that. */
    if (!FollowCamObstructOwnsSearch() OR AlphaCam > FOLLOW_CAM_OBSTRUCT_PITCH_MAX)
        return FALSE;

    /* How long he has been out of sight. The player's hand on the camera starts
     * it again, and so does a while in which he was not drawn at all, or a
     * clock set back. */
    if (!FollowCamLost OR ManualCameraOrbitActive OR CheckKey(K_LBRACKET) OR CheckKey(K_RBRACKET) OR TimerRefHR - FollowCamLostLast > FOLLOW_CAM_OBSTRUCT_LOST_MS) {
        FollowCamLost = TRUE;
        FollowCamLostSince = TimerRefHR;
        FollowCamLostTurned = FALSE;
    }
    FollowCamLostLast = TimerRefHR;

    /* A climb that failed did so from the side the camera was on. Hidden from
     * another, he gets another. */
    if (FollowCamObstructFailed >= 0) {
        S32 turned = FollowCamAngleDiff(BetaCam, FollowCamObstructFailedBeta);

        if (turned > FOLLOW_CAM_OBSTRUCT_FAILED_TURN OR turned < -FOLLOW_CAM_OBSTRUCT_FAILED_TURN)
            FollowCamObstructForgetSpot();
    }

    if (FollowCamObstructExtra < FollowCamObstructTarget) {
        /* Drawn twice between two updates, the first draw's word stands. */
        if (!FollowCamObstructHurrying)
            FollowCamObstructHurrying = 1;
        FollowCamNoteHidden(2);
        return TRUE;
    }

    /* The clearance has given all that was asked of it and he is hidden all the
     * same. The search may not see what is in the way; the render does, so its
     * word is taken and the view is raised a step, and held there for as long
     * as he stays near. Not for long: what a short climb does not clear is not
     * cleared by looking straight down on it either. */
    if (FollowCamObstructAsk > FollowCamObstructFailed) {
        S32 floor = FollowCamObstructExtra + FOLLOW_CAM_OBSTRUCT_HIDDEN_STEP;

        FollowCamObstructFloorX = ptr3d->X;
        FollowCamObstructFloorZ = ptr3d->Z;

        if (FollowCamObstructClimb < FOLLOW_CAM_OBSTRUCT_CLIMB_MAX AND AlphaCam + floor <= FOLLOW_CAM_OBSTRUCT_CLIMB_PITCH) {
            FollowCamObstructClimb += FOLLOW_CAM_OBSTRUCT_HIDDEN_STEP;
            FollowCamObstructFloor = floor;
            FollowCamObstructTarget = floor;
            FollowCamObstructHurrying = 2;
            FollowCamNoteHidden(2);
            return TRUE;
        }

        /* It has not shown him, so the view eases back down, and stays there
         * until he has walked on, or is hidden from another side. */
        FollowCamObstructFailed = FollowCamObstructAsk;
        FollowCamObstructFailedBeta = BetaCam;
        FollowCamObstructFloor = 0;
        FollowCamObstructTarget = 0;
    }

    /* Out of sight for a moment, he walks out again by himself more often than
     * not, and the pan the player set is still his. For longer than that, the
     * camera goes to him. Once: hidden there too, he is left alone until he
     * has been seen. */
    if (!FollowCamLostTurned AND TimerRefHR - FollowCamLostSince >= FOLLOW_CAM_OBSTRUCT_LOST_MS) {
        FollowCamLostTurned = TRUE;
        FollowCamTurnBehind();
        FollowCamNoteHidden(3);
    }
    return TRUE;
}

S32 FollowCamOrbitLag(void) {
    return FollowCamAngleDiff(FollowCamTargetBeta, BetaCam);
}

void FollowCamSyncTarget(void) {
    FollowCamTargetBeta = BetaCam;
    /* The caller has just put the camera somewhere with a cut. */
    FollowCamEaseRestart();
    /* A cut clears the rain splashes, as every camera move did in the original.
     * Here and not in AffScene: the update later this frame may still ask the
     * redraw to keep them (KeepImpactRain). */
    ClearImpactRain();
    FollowCamBlendCut();
}

/* --- The interior view's sub-tile position ---------------------------------- */
/* The tile the view is centred on, in world units: `Start*Cube`, which the follow moves a brick at
 * a time and a camera zone's shot sets directly. It is the RENDER's anchor -- the brick window is
 * walked from it and GRILLE.CPP's lattice is blitted at its corner -- and it is not where the eye
 * has to be: the projection is a linear function of the camera position, so an eye anywhere within
 * a brick of it is the same picture, shifted (`iso_view_eye` below). */
static void iso_view_tile(S32 *x, S32 *y, S32 *z) {
    *x = StartXCube * SIZE_BRICK_XZ;
    *y = StartYCube * SIZE_BRICK_Y;
    *z = StartZCube * SIZE_BRICK_XZ;
}

/* Whether the follow is the thing placing the interior camera at all. A camera zone's shot, the map
 * screen and every exterior are somebody else's: the eye ends where their view begins, or a pan
 * would outlive the state that produced it and the frame a zone took the view would glide in from the
 * last one. */
static S32 iso_view_owned(void) {
    return FollowCamInterior AND CubeMode == CUBE_INTERIEUR AND !CameraZone AND !ModeLabyrinthe;
}

S32 FollowCamIsoOwned(void) {
    return iso_view_owned();
}

/* Whether the hero may stand off the middle: while the player walks him under the follow's own view. A
 * cutscene, and a script's view of somebody else, have the middle, as the designers framed them. */
static S32 iso_view_can_look(void) {
    return iso_view_owned() AND !CinemaMode AND NumObjFollow == NUM_PERSO;
}

/* Where the view looks this frame. */
static S32 iso_view_look(void) {
    return iso_view_can_look() ? FollowCamInteriorLook : FOLLOW_CAM_LOOK_MIDDLE;
}

/* Whether the eye is close enough to its tile for the distance to be a pan rather than a cut.
 * Walking cannot get this far: the eye sits on the hero, who is inside that tile. What does arrive
 * here is the TILE being moved by something else -- a respawn, a savegame load, a script that
 * re-points the camera -- and that is a cut, so the eye is placed rather than flown. */
static S32 iso_view_near(S32 tx, S32 ty, S32 tz) {
    S32 dx = FollowCamIsoViewX - tx;
    S32 dy = FollowCamIsoViewY - ty;
    S32 dz = FollowCamIsoViewZ - tz;

    return (dx <= FOLLOW_CAM_ISO_LAG_CUT AND dx >= -FOLLOW_CAM_ISO_LAG_CUT
                                                       AND dy <= FOLLOW_CAM_ISO_LAG_CUT AND dy >= -FOLLOW_CAM_ISO_LAG_CUT
                                                                                                      AND dz <= FOLLOW_CAM_ISO_LAG_CUT AND dz >= -FOLLOW_CAM_ISO_LAG_CUT);
}

/* WHERE THE EYE BELONGS: THE HERO HIMSELF, NOT THE TILE HE IS STANDING ON.
 *
 * A tile is 512 units (24 pixels) and `Start*Cube` moves only when he crosses one, so a camera that
 * eases toward the TILE holds the picture still for as long as he takes to walk a brick and then
 * spends a handful of frames catching up the whole of it -- measured in cube 143 by
 * tests/automation/test_camera_interior_follow.sh: five still frames, then 256, 128, 64, 32 and 16
 * units in five, once per brick and once per axis. That is a stutter however smoothly the catch-up
 * itself is shaped, and it is the whole of "the interior camera jumps".
 *
 * His own position moves every tick, so THAT is the target, and the eye is placed on it exactly
 * (FollowCamIsoGlide below): the picture then moves one frame's walk of his at a time, while the
 * tile stays where it is, which is all it was ever needed for. The eye is still inside the tile's
 * neighbourhood, which is what keeps `iso_view_near` a comparison and not a cut.
 *
 * With the follow off, or the view somebody else's, this is the tile's corner: the classic
 * isometric camera, and what every frame the follow does not own gets. */
static void iso_view_eye(S32 *x, S32 *y, S32 *z) {
    if (iso_view_owned()) {
        T_OBJ_3D *ptr3d = &ListObjet[NumObjFollow].Obj;

        *x = ptr3d->X;
        *y = ptr3d->Y;
        *z = ptr3d->Z;
        return;
    }

    iso_view_tile(x, y, z);
}

void FollowCamIsoGlideReset(void) {
    FollowCamIsoViewSet = FALSE;
    /* A cut: no blend runs across it, and none starts from the view before it. */
    FollowCamIsoBlendOn = FALSE;
    FollowCamIsoShownSet = FALSE;
    FollowCamIsoOwnerFresh = TRUE;
    FollowCamIsoDrawnSinceCut = FALSE;
}

/* Milliseconds left of the interior blend, 0 when none runs (camtrace's `ibl`). */
static S32 iso_blend_left(void) {
    S32 left;

    if (!FollowCamIsoBlendOn)
        return 0;
    left = FollowCamIsoBlendDur - (S32)(TimerRefHR - FollowCamIsoBlendStart);
    return left < 1 ? 1 : left; /* on until the frame that shows its end */
}

/* A push is one pick however long it is held; rolled on to another corner without letting go, it is a new
 * one. With no pad the stick reads as let go. The setting is all it writes: the glide there is
 * iso_view_note_owner's, as for a value from the console or the menu. */
void FollowCamIsoStick(void) {
    S16 x = 0, y = 0;
    S32 corner;

    if (!iso_view_can_look() OR !GamepadCameraAnalog)
        return;

    JoystickGetRightStick(&x, &y);
    if (FollowCamLookStickLetGo(x, y))
        FollowCamIsoStickCorner = 0;
    corner = FollowCamLookStickCorner(x, y);
    if (corner == 0 OR corner == FollowCamIsoStickCorner)
        return;

    FollowCamIsoStickCorner = corner;
    FollowCamInteriorLook = corner;
}

S32 FollowCamIsoToMiddle(void) {
    if (!iso_view_can_look() OR FollowCamInteriorLook == FOLLOW_CAM_LOOK_MIDDLE)
        return FALSE;
    FollowCamInteriorLook = FOLLOW_CAM_LOOK_MIDDLE;
    return TRUE;
}

S32 FollowCamIsoTakesStick(void) {
    return FollowCamInterior AND CubeMode == CUBE_INTERIEUR AND !ModeLabyrinthe;
}

/* WHO HAS THE VIEW CHANGED HANDS: the follow's (the eye on the hero) and a camera zone's or a
 * scripted shot's (the tile it set). Either way the view the frame shows would jump to the new
 * owner's in one frame -- measured in a play test at 55 pixels when a shot in Twinsen's house ended
 * -- so the picture is carried there over cam_shot_blend_ms instead, from wherever it was last
 * shown. Only with the follow on: with it off the classic camera cuts, as it always has. Called by
 * both placements (CameraCenter's and the glide's) before either moves the view, because a zone
 * takes the view through CameraCenter(0), between two glides.
 *
 * Where the view looks changes the same way (cam_interior_look): another corner picked, or a cutscene
 * that has the middle. Not with the object the view is on: that is a cut. One the player picks takes
 * FOLLOW_CAM_LOOK_MS; a shot's and a cutscene's hand-over keep their own length, with a corner or
 * without. */
static void iso_view_note_owner(void) {
    S32 owned = iso_view_owned();
    S32 look = iso_view_look();
    S32 canLook = iso_view_can_look();
    S32 moved = (look != FollowCamIsoWasLook) && (NumObjFollow == FollowCamIsoWasObj);
    S32 picked = moved && canLook && FollowCamIsoCouldLook;

    S32 handover = (owned != FollowCamIsoWasOwned || moved) && FollowCamInterior && (FollowCamShotBlendMs > 0);
    S32 shownHere = (CubeMode == CUBE_INTERIEUR) && FollowCamIsoShownSet && (FollowCamIsoShownCube == NumCube);

    /* The first owner after a cut (a scene load, the centre key, a recentre, an exterior) is where
       the view starts, not a hand-over: that frame is the cut's. */
    if (FollowCamIsoOwnerFresh)
        handover = FALSE;
    FollowCamIsoOwnerFresh = FALSE;

    if (handover AND shownHere)
        iso_view_blend_from_shown(picked ? FOLLOW_CAM_LOOK_MS : 0);
    FollowCamIsoWasOwned = owned;
    FollowCamIsoWasLook = look;
    FollowCamIsoCouldLook = canLook;
    FollowCamIsoWasObj = NumObjFollow;
}

/* Start a blend from the view on screen (iso_view_note_owner's rule, without the change of owner).
 * ON SCREEN means drawn: a room that opens inside a camera zone has the follow's view set up by the
 * load and the zone's shot written over it on the first tick, before any frame shows it, so a blend
 * from it would open the room sliding in from a view nobody saw (570 pixels in cube 202). It takes
 * `ms`, or with 0 as long as its distance needs. */
static void iso_view_blend_from_shown(S32 ms) {
    S32 shownHere = (CubeMode == CUBE_INTERIEUR) && FollowCamIsoShownSet && (FollowCamIsoShownCube == NumCube);

    if (!FollowCamInterior OR FollowCamShotBlendMs <= 0 OR FollowCamIsoOwnerFresh OR !shownHere
                                                          OR !FollowCamIsoDrawnSinceCut)
        return;

    FollowCamIsoBlendFromX = FollowCamIsoShownX;
    FollowCamIsoBlendFromY = FollowCamIsoShownY;
    FollowCamIsoBlendFromZ = FollowCamIsoShownZ;
    FollowCamIsoBlendFromAtX = FollowCamIsoShownAtX;
    FollowCamIsoBlendFromAtY = FollowCamIsoShownAtY;
    FollowCamIsoBlendStart = TimerRefHR;
    FollowCamIsoBlendDur = ms;
    FollowCamIsoBlendDurPending = (ms <= 0);
    FollowCamIsoBlendOn = TRUE;
}

void FollowCamIsoShotTookView(void) {
    /* A zone is about to write a new shot. From the follow's view this is also a change of owner,
       which iso_view_note_owner would catch one call later; starting it here covers the case it
       cannot see: one zone's shot replacing another's, with nobody else owning the view between. */
    iso_view_blend_from_shown(0);
}

/* The eye the frame shows: the view's own, or while a blend runs, that far from where the blend
 * started toward the view as it is now (which moves with the hero, so the blend lands on him). `atX`
 * and `atY` are where on the picture it is, off the middle (cam_interior_look). */
static void iso_view_shown(S32 *x, S32 *y, S32 *z, S32 *atX, S32 *atY) {
    S32 look = iso_view_look();

    *x = FollowCamIsoViewX;
    *y = FollowCamIsoViewY;
    *z = FollowCamIsoViewZ;
    *atX = FollowCamLookShareX(look);
    *atY = FollowCamLookShareY(look);

    if (!FollowCamIsoBlendOn)
        return;

    /* AS LONG AS THE DISTANCE NEEDS. A blend starts before its new owner has placed the view (a zone
       writes its shot after the hand-over is noted), so its length is set here, on the first frame
       that knows where it ends: the farther, the longer (FollowCamIsoGlideMs). */
    if (FollowCamIsoBlendDurPending) {
        S32 dx = *x - FollowCamIsoBlendFromX;
        S32 dy = *y - FollowCamIsoBlendFromY;
        S32 dz = *z - FollowCamIsoBlendFromZ;
        /* A place on the picture is in its own pixels; the glide's are the 1997 view's (IsoScale). */
        S32 atPx = FollowCamLookPx(*atX - FollowCamIsoBlendFromAtX, ModeDesiredX) * ISO_SCALE_ONE / IsoScale;
        S32 atPy = FollowCamLookPx(*atY - FollowCamIsoBlendFromAtY, ModeDesiredY) * ISO_SCALE_ONE / IsoScale;

        FollowCamIsoBlendDur = FollowCamIsoGlideMs(FollowCamIsoPanX(dx, dz) + atPx, FollowCamIsoPanY(dx, dy, dz) + atPy,
                                                   FollowCamShotBlendMs, FOLLOW_CAM_ISO_GLIDE_MS_PER_PX,
                                                   FOLLOW_CAM_ISO_GLIDE_MAX_MS);
        FollowCamIsoBlendDurPending = FALSE;
    }

    S32 elapsed = (S32)(TimerRefHR - FollowCamIsoBlendStart);
    S32 w = elapsed < 0 ? 1000 : FollowCamBlendWeight(elapsed, FollowCamIsoBlendDur);

    if (w >= 1000) {
        FollowCamIsoBlendOn = FALSE;
        return;
    }
    *x = FollowCamBlendValue(FollowCamIsoBlendFromX, *x, w);
    *y = FollowCamBlendValue(FollowCamIsoBlendFromY, *y, w);
    *z = FollowCamBlendValue(FollowCamIsoBlendFromZ, *z, w);
    *atX = FollowCamBlendValue(FollowCamIsoBlendFromAtX, *atX, w);
    *atY = FollowCamBlendValue(FollowCamIsoBlendFromAtY, *atY, w);
}

/* Bring the eye onto where it belongs: the follow not owning the view, a tile something other than
 * the follow moved, and the first frame there is one. */
static void iso_view_place(S32 ex, S32 ey, S32 ez) {
    FollowCamIsoViewX = ex;
    FollowCamIsoViewY = ey;
    FollowCamIsoViewZ = ez;
    FollowCamIsoViewSet = TRUE;
}

/* The pan the view wants this frame: the distance between where the eye belongs and its tile, as
 * pixels, and where on the picture the eye is to be. Zero off the follow, outside interiors, and when
 * that distance is too large to be a pan (a new cube before CameraCenter has placed the view on it). */
static void iso_view_pan_wanted(S32 *x, S32 *y, S32 *sx, S32 *sy, S32 *sz, S32 *atX, S32 *atY) {
    S32 tx, ty, tz;

    *x = 0;
    *y = 0;
    *atX = 0;
    *atY = 0;
    iso_view_tile(sx, sy, sz);

    if (!FollowCamIsoViewSet OR CubeMode != CUBE_INTERIEUR)
        return;

    iso_view_tile(&tx, &ty, &tz);
    iso_view_shown(sx, sy, sz, atX, atY);
    /* A blend may carry the picture several tiles from its tile; the whole cube is drawn and
       clipped to the screen (AffGrille), so any pan is drawable. Without one, a view this far from
       its tile is a cut. */
    if (!FollowCamIsoBlendOn AND !iso_view_near(tx, ty, tz)) {
        iso_view_tile(sx, sy, sz);
        *atX = 0;
        *atY = 0;
        return;
    }

    /* At the interior view's scale (ISOVIEW.H): the projectors scale every offset. The place on the
       picture is a share of the picture, whatever the scale. */
    *x = ISO_PX(FollowCamIsoPanX(*sx - tx, *sz - tz)) + FollowCamLookPx(*atX, ModeDesiredX);
    *y = ISO_PX(FollowCamIsoPanY(*sx - tx, *sy - ty, *sz - tz)) + FollowCamLookPx(*atY, ModeDesiredY);
}

/* Move the projection centre to the pan the view wants now. Only a frame that redraws the bricks does
 * this: the lattice is blitted once into the background and kept, while every object is projected
 * afresh, so a pan that moves on any other frame moves the actors and not the room they stand in. */
static void iso_view_take_pan(S32 baseX, S32 baseY) {
    S32 panX, panY, sx, sy, sz, atX, atY;

    iso_view_pan_wanted(&panX, &panY, &sx, &sy, &sz, &atX, &atY);

    FollowCamIsoShownX = sx;
    FollowCamIsoShownY = sy;
    FollowCamIsoShownZ = sz;
    FollowCamIsoShownAtX = atX;
    FollowCamIsoShownAtY = atY;
    FollowCamIsoShownSet = (CubeMode == CUBE_INTERIEUR);
    FollowCamIsoShownCube = NumCube;
    FollowCamIsoCentreX = baseX;
    FollowCamIsoCentreY = baseY;
    FollowCamIsoPanAppliedX = panX;
    FollowCamIsoPanAppliedY = panY;
    FollowCamIsoPanTileX = StartXCube;
    FollowCamIsoPanTileY = StartYCube;
    FollowCamIsoPanTileZ = StartZCube;

    SetIsoProjection(baseX + panX, baseY + panY);
}

/* THE PAN ON SCREEN, NOT THE ONE WANTED. Init3DView and CameraCenter also run inside the game's modal
 * loops -- a dialogue drawing the item just used in its corner restores the view through both, every
 * frame -- and those loops draw objects over bricks they do not redraw. Read afresh here, a blend still
 * running moved the actors with the clock while the room stayed where it was last drawn, and once the
 * blend was over the glide found the pan already in place and never redrew it: Twinsen walked through
 * walls until a menu or a door redrew the scene. The pan changes only with the bricks: on the glide's
 * frame, on any full redraw (FollowCamIsoBricksRedrawn), or here when the tile itself has moved. */
void FollowCamIsoCentre(S32 baseX, S32 baseY) {
    if (CubeMode != CUBE_INTERIEUR) {
        FollowCamIsoPanAppliedX = 0;
        FollowCamIsoPanAppliedY = 0;
    } else if (StartXCube != FollowCamIsoPanTileX OR StartYCube != FollowCamIsoPanTileY OR StartZCube != FollowCamIsoPanTileZ) {
        /* The tile moved (a camera zone's shot, a found object's close-up): the bricks are redrawn
           for the new one, and the pan it wants is the one that picture is drawn with. */
        iso_view_take_pan(baseX, baseY);
        return;
    }
    FollowCamIsoCentreX = baseX;
    FollowCamIsoCentreY = baseY;

    SetIsoProjection(baseX + FollowCamIsoPanAppliedX, baseY + FollowCamIsoPanAppliedY);
}

/* The pan the picture is drawn with, on top of the one FollowCamIsoCentre keeps, and off again. The
 * water's clip line goes with it, as in iso_view_apply_pan. */
static void iso_view_shift_pan(S32 dx, S32 dy) {
    if (!dx AND !dy)
        return;
    FollowCamIsoPanAppliedX += dx;
    FollowCamIsoPanAppliedY += dy;
    SetIsoProjection(FollowCamIsoCentreX + FollowCamIsoPanAppliedX, FollowCamIsoCentreY + FollowCamIsoPanAppliedY);
    if (FlagWater)
        FlagWater += dy;
}

/* FollowCamBetweenPlace indoors: the eye is on the followed object, so it goes where he is drawn. The
 * tile, the owner and the blend are the glide's, which has run on this frame already.
 *
 * The pan is in pixels of the screen here, where iso_view_pan_wanted's is in the original's, scaled: at
 * 1080 lines that is two or three pixels at a time under a hero who moves by one, and he would shake
 * with every frame there is between two steps. */
static S32 iso_view_place_between(S32 between, S32 redraw) {
    S32 dx = 0, dy = 0;

    if (between AND iso_view_owned() AND FollowCamIsoViewSet) {
        const S32 eyeX = FollowCamIsoViewX, eyeY = FollowCamIsoViewY, eyeZ = FollowCamIsoViewZ;
        S32 tx, ty, tz, sx, sy, sz, atX, atY;

        iso_view_eye(&FollowCamIsoViewX, &FollowCamIsoViewY, &FollowCamIsoViewZ);
        iso_view_tile(&tx, &ty, &tz);
        if (FollowCamIsoBlendOn OR iso_view_near(tx, ty, tz)) {
            iso_view_shown(&sx, &sy, &sz, &atX, &atY);
            sx -= tx;
            sy -= ty;
            sz -= tz;
            dx = (S32)(((S64)(3 * (sz - sx)) * IsoScale) >> (6 + ISO_SCALE_SHIFT)) + FollowCamLookPx(atX, ModeDesiredX) - FollowCamIsoPanAppliedX;
            dy = (S32)(((S64)(15 * sy - 6 * (sx + sz)) * IsoScale) >> (8 + ISO_SCALE_SHIFT)) + FollowCamLookPx(atY, ModeDesiredY) - FollowCamIsoPanAppliedY;
        }
        iso_view_place(eyeX, eyeY, eyeZ);
    }

    if (!redraw AND dx == FollowCamIsoApartX AND dy == FollowCamIsoApartY)
        return FALSE;

    FollowCamIsoPlacedX = dx;
    FollowCamIsoPlacedY = dy;
    FollowCamScenePlaced = TRUE;
    return TRUE;
}

S32 FollowCamBetweenPlace(U32 num, U32 den, S32 redraw) {
    if (CubeMode == CUBE_INTERIEUR)
        return iso_view_place_between(num < den, redraw);
    return view_place(num, den, redraw);
}

void FollowCamSceneBegin(void) {
    if (FollowCamSceneDepth++ > 0)
        return;
    if (CubeMode == CUBE_INTERIEUR)
        iso_view_shift_pan(FollowCamIsoApartX, FollowCamIsoApartY);
    else if (FollowCamSceneApart)
        view_set(&FollowCamSceneView);
}

void FollowCamSceneEnd(void) {
    if (--FollowCamSceneDepth > 0)
        return;
    FollowCamScenePlaced = FALSE;
    if (CubeMode == CUBE_INTERIEUR)
        iso_view_shift_pan(-FollowCamIsoApartX, -FollowCamIsoApartY);
    else if (FollowCamSceneApart)
        view_set(&FollowCamShown);
}

/* Put the projection centre on the pan the view wants, and note the view as the one on screen: the
 * caller is about to draw the bricks with it. Returns TRUE when the pan moved, which is a frame the
 * whole scene must be redrawn on. */
static S32 iso_view_apply_pan(void) {
    S32 panX, panY, sx, sy, sz, atX, atY;

    if (CubeMode != CUBE_INTERIEUR) {
        /* An exterior's projection is Init3DExtView's; nothing of the pan survives into it. */
        FollowCamIsoPanAppliedX = 0;
        FollowCamIsoPanAppliedY = 0;
        FollowCamIsoBlendOn = FALSE;
        FollowCamIsoShownSet = FALSE;
        FollowCamIsoOwnerFresh = TRUE;
        FollowCamIsoDrawnSinceCut = FALSE;
        return 0;
    }

    iso_view_pan_wanted(&panX, &panY, &sx, &sy, &sz, &atX, &atY);
    S32 moved = (panX != FollowCamIsoPanAppliedX OR panY != FollowCamIsoPanAppliedY);
    S32 oldPanY = FollowCamIsoPanAppliedY;

    /* Taken even when nothing moves: this is the view a blend that starts next starts from (a camera
       zone taking the view back after a found object's close-up). */
    iso_view_take_pan(FollowCamIsoCentreX, FollowCamIsoCentreY);

    /* The camera has not moved, but the water clip line is a projected Y and the centre has: it moves
       with the picture. It was measured where the hero went into the water (OBJECT.CPP), so it is
       shifted, not projected again from where he stands now. */
    if (FlagWater)
        FlagWater += FollowCamIsoPanAppliedY - oldPanY;
    return moved;
}

void FollowCamIsoBricksRedrawn(void) {
    if (CubeMode == CUBE_INTERIEUR) {
        iso_view_apply_pan();
        FollowCamIsoApartX = FollowCamScenePlaced ? FollowCamIsoPlacedX : 0;
        FollowCamIsoApartY = FollowCamScenePlaced ? FollowCamIsoPlacedY : 0;
        iso_view_shift_pan(FollowCamIsoApartX, FollowCamIsoApartY);
    }
}

/* A CUT THE FOLLOW OWNS PUTS ITS TILE UNDER THE HERO. A scene load and the centre key aim the
 * classic camera a few bricks ahead of him (CameraCenter's DISTANCE_VISEE): five tiles in cube 0.
 * That is too far to pan, so the follow used to walk the tile to him half the gap a frame, and the
 * room jumped 24 to 79 pixels a frame for the first five frames after a load. The tile goes to his
 * own brick in the cut's frame instead, and the eye's pan starts from there: the tile PERSO.CPP's
 * recentre would reach a few frames later, kept inside the cube the same way. Returns TRUE when the
 * tile moved. */
static S32 iso_view_snap_tile(void) {
    T_OBJ_3D *ptr3d = &ListObjet[NumObjFollow].Obj;
    S32 xm, ym, zm;

    if (!iso_view_owned())
        return FALSE;

    xm = ptr3d->X / SIZE_BRICK_XZ;
    ym = ptr3d->Y / SIZE_BRICK_Y;
    zm = ptr3d->Z / SIZE_BRICK_XZ;
    if (xm >= SIZE_CUBE_X)
        xm = SIZE_CUBE_X - 1;
    if (zm >= SIZE_CUBE_Z)
        zm = SIZE_CUBE_Z - 1;
    if (StartXCube == xm AND StartYCube == ym AND StartZCube == zm)
        return FALSE;

    StartXCube = xm;
    StartYCube = ym;
    StartZCube = zm;
    return TRUE;
}

/* Whether the frame is a cut the follow owns: nothing placed yet, or the eye left too far from its
 * tile to pan (iso_view_near). */
static S32 iso_view_owned_cut(void) {
    S32 tx, ty, tz;

    iso_view_tile(&tx, &ty, &tz);
    return iso_view_owned() AND(!FollowCamIsoViewSet OR !iso_view_near(tx, ty, tz));
}

void FollowCamIsoPlaceView(void) {
    S32 ex, ey, ez, tx, ty, tz;

    iso_view_note_owner();
    if (iso_view_owned_cut())
        iso_view_snap_tile();
    iso_view_eye(&ex, &ey, &ez);
    iso_view_tile(&tx, &ty, &tz);

    /* THE EYE IS WHERE THE LAST FRAME LEFT IT: the tick moves the hero, the glide below places the
     * eye on him, and this reads the result. So a view that is not owned, not primed, or left too far
     * from its tile to be a glide is the only case that gets put back in place here. */
    if (!iso_view_owned() OR !FollowCamIsoViewSet OR !iso_view_near(tx, ty, tz))
        iso_view_place(ex, ey, ez);

    if (CubeMode == CUBE_INTERIEUR)
        FollowCamIsoCentre(FollowCamIsoCentreX, FollowCamIsoCentreY);
}

/* The glide proper; FollowCamIsoGlide below notes the frame it places as drawn. */
static S32 iso_view_glide(void) {
    S32 ex, ey, ez, tx, ty, tz;

    iso_view_note_owner();
    iso_view_eye(&ex, &ey, &ez);
    iso_view_tile(&tx, &ty, &tz);

    if (!iso_view_owned() OR !FollowCamIsoViewSet OR !iso_view_near(tx, ty, tz)) {
        /* On the tile, or not ours: nothing to ease, and the frame the view is put there is
         * CameraCenter's. */
        if (iso_view_owned_cut() AND iso_view_snap_tile()) {
            /* The camera is the tile, so it moves with it, and the whole scene is redrawn. */
            iso_view_place(ex, ey, ez);
            iso_view_take_pan(FollowCamIsoCentreX, FollowCamIsoCentreY);
            SetIsoCamera(StartXCube * SIZE_BRICK_XZ, StartYCube * SIZE_BRICK_Y, StartZCube * SIZE_BRICK_XZ);
            return 1;
        }
        iso_view_place(ex, ey, ez);
        return iso_view_apply_pan();
    }

    /* ON HIM, AND NOTHING ELSE. `iso_view_eye` above is his own position, so the only question left
     * here is whether the eye is already on it: if it is, the frame has nothing to redraw.
     *
     * It used to close HALF the distance to him every frame, on the theory that a target which moves
     * leaves a standing lag of about two frames of his walk and the eye covers one frame of it per
     * frame. What that measures, in cube 143 with `camtrace`, is a lag that never closes: the eye is
     * still up to 39 units of z behind the position it was placed from -- a pixel of iso picture --
     * for the whole of a walk, so the projection draws him that pixel off the centre of the screen
     * while he moves. When he stops, the eye finishes closing it: the room slides that last pixel under
     * a hero who is no longer moving, which a player reads as the screen jumping by itself, with
     * nothing on it having moved to cause it. It is worst after a tap -- the shortest walk there is,
     * where that catch-up is most of what is seen.
     *
     * There is nothing to smooth in a target that is his own position. A camera that is behind it is
     * only ever late, so the eye is placed ON him: the picture then moves exactly as far as he does,
     * on the frame he does, and stops when he does. */
    /* THE EYE IS BOOKKEEPING; THE PICTURE MOVES BY WHOLE PIXELS. The camera itself stays on the
     * tile's corner, and the pan is added to the projection centre (`FollowCamIsoCentre`) and to the
     * brick lattice alike. Moving the camera instead shifts the picture by the same amount on paper,
     * but every projected point then rounds its own fraction of a pixel together with the eye's, while
     * the lattice rounds the eye's alone: a still door, a sprite or its clip window drifts a pixel
     * against the wall behind it, frame by frame, as the eye moves (5 still objects in cube 143's walk,
     * none with this). A shift in whole pixels rounds nothing. A frame whose pan did not change (he
     * stood still, and no blend runs) redraws nothing. */
    iso_view_place(ex, ey, ez);

    /* THE TILE FOLLOWS HIM ACROSS, NOT UP OR DOWN, so a lift or a long fall carries the eye away from
     * it until it is too far to pan. The test above asked where the eye WAS; asked only there, the
     * frame he crosses that distance would be drawn with no pan at all and the next one with the tile
     * moved: the room jumped 43 pixels for one frame and back (cube 220 of the demo, riding up). The
     * tile goes to him in the frame he gets there, which moves nothing on screen. */
    if (!iso_view_near(tx, ty, tz) AND iso_view_snap_tile()) {
        iso_view_take_pan(FollowCamIsoCentreX, FollowCamIsoCentreY);
        SetIsoCamera(StartXCube * SIZE_BRICK_XZ, StartYCube * SIZE_BRICK_Y, StartZCube * SIZE_BRICK_XZ);
        return 1;
    }
    return iso_view_apply_pan();
}

S32 FollowCamIsoGlide(void) {
    S32 redraw = iso_view_glide();

    /* The last call before AffScene: what it placed is what this frame draws. */
    FollowCamIsoDrawnSinceCut = (CubeMode == CUBE_INTERIEUR);
    return redraw;
}

void FollowCamIsoPan(S32 *x, S32 *y) {
    /* The pan the projection centre carries, not the one the view wants: the lattice has to move by
     * exactly what the projected points moved by, and that is whatever `FollowCamIsoCentre` last
     * applied. */
    if (CubeMode != CUBE_INTERIEUR) {
        *x = 0;
        *y = 0;
        return;
    }

    *x = FollowCamIsoPanAppliedX;
    *y = FollowCamIsoPanAppliedY;
}

void FollowCamWorldAnchorRebase(void) {
    FollowCamAnchorHeroBeta = ListObjet[NumObjFollow].Obj.Beta & 4095;
}

void FollowCamLendToShot(S32 shotBeta) {
    if (!FollowCamZoneReturn AND !FollowCamZoneAnchor)
        return;

    /* Per axis, and only if it is not already out. A second shot firing while
     * the first still has the camera, or while it is on its way back, changes
     * what is on screen but not what is owed: that is still whatever the Auto
     * camera had before the first one. An axis the player has since set by hand
     * is theirs, so it is lent afresh from where they left it. */
    if (!(FollowCamLoan & FOLLOW_CAM_LOAN_YAW)) {
        /* Straight out of a cutscene the pan is whatever its last shot left,
         * which nobody chose: what is owed then is behind the hero. */
        FollowCamLentPan = FollowCamWasCinema ? 0 : (AddBetaCam & 4095);
        /* The facing the pan was last measured from: the hero may have turned
         * since in this step's object loop, which the update has not seen. */
        FollowCamLentHeroBeta = FollowCamWasCinema ? (ListObjet[NumObjFollow].Obj.Beta & 4095) : FollowCamAnchorHeroBeta;
        FollowCamLoan |= FOLLOW_CAM_LOAN_YAW;
    }
    if (!(FollowCamLoan & FOLLOW_CAM_LOAN_PITCH)) {
        /* The camera's own pitch, and not whatever AlphaCam holds as the shot
         * fires. A door's recentre runs the obstruction search on the arrival
         * frame, just ahead of the zone over that door, and the search leaves a
         * pitch of its own (767 at the Tavern, above anything the player can
         * tilt to). Lent as found, that is what the return would hand back. */
        if (FollowCamOwnAlpha < 0)
            FollowCamOwnAlpha = AlphaCam; /* nothing better is known yet */
        FollowCamLentAlpha = FollowCamOwnAlpha;
        FollowCamLoan |= FOLLOW_CAM_LOAN_PITCH;
    }
    FollowCamLoan &= ~FOLLOW_CAM_LOAN_RETURNING;
    FollowCamShotBeta = shotBeta & 4095;
}

void FollowCamNoteOwnPitch(S32 alpha) {
    FollowCamOwnAlpha = alpha;
}

S32 FollowCamOwnPitch(void) {
    return FollowCamOwnAlpha;
}

/* How far a saved pitch may be from what the search gives for the same view and
 * still be its answer. The Steam Classic's saves are up to 16 units off. */
#define FOLLOW_CAM_SEARCH_MATCH 20

/* The search answers the same for the same view, so a pitch it wrote can be told
 * by asking it again. A tilt of the player's that happens to be its answer is
 * lost, but not from the picture: cam_obstruct adds the same clearance there. */
static S32 FollowCamPitchIsSearched(S32 preset) {
    S32 saved = AlphaCam;
    S32 needed;

    if (CubeMode != CUBE_EXTERIEUR)
        return FALSE;

    AlphaCam = preset;
    needed = FollowCamNeededPitch(&ListObjet[NumObjFollow].Obj);
    AlphaCam = saved;

    return needed != preset AND abs(needed - saved) <= FOLLOW_CAM_SEARCH_MATCH;
}

void FollowCamNoteLoadedPitch(void) {
    S32 preset = DefAlphaCam[VueCamera >= 0 AND VueCamera < NB_VUE_CAMERA ? VueCamera : 0];
    S32 players = (AlphaCam >= FOLLOW_CAM_ALPHA_MIN AND AlphaCam <= FOLLOW_CAM_ALPHA_MAX);
    S32 n;

    /* A camera zone stays active while the hero is in its box. */
    for (n = 0; n < NbZones; n++) {
        if (ListZone[n].Type == 1 AND(ListZone[n].Info7 & ZONE_ACTIVE) AND ListZone[n].Info3 == AlphaCam)
            players = FALSE;
    }

    if (players AND FollowCamPitchIsSearched(preset))
        players = FALSE;

    FollowCamOwnAlpha = players ? AlphaCam : preset;
    FollowCamTakesOver = TRUE;
}

void FollowCamPlayerTook(S32 yaw, S32 pitch) {
    FollowCamHeldCube = -1;
    if (yaw)
        FollowCamLoan &= ~FOLLOW_CAM_LOAN_YAW;
    if (pitch) {
        FollowCamLoan &= ~FOLLOW_CAM_LOAN_PITCH;
        FollowCamOwnAlpha = AlphaCam; /* callers tilt and clamp first, so this is where they left it */
    }
    if (!(FollowCamLoan & (FOLLOW_CAM_LOAN_YAW | FOLLOW_CAM_LOAN_PITCH)))
        FollowCamLoan = 0;
}

void FollowCamForgetLoan(void) {
    FollowCamLoan = 0;
    /* The same moments are cuts for the eases paced by the clock, and a load
     * among them has just set that clock from the save. */
    FollowCamEaseRestart();
    FollowCamBlendCut();
}

void FollowCamNoteFrame(void) {
    if (!FollowCamera)
        FollowCamTakesOver = TRUE; /* it has the classic camera's view when it is switched on */

    FollowCamFrame++;
    FollowCamEaseDt = 0;
    /* After this step's zone check, which is the last thing a cut has to keep
     * from blending. */
    FollowCamCutThisStep = FALSE;
}

void FollowCamNoteCinema(S32 cinema) {
    /* The first frame after a cutscene. A shot that fired on it, over the spot
     * the script left the hero at, was lent the cutscene's leftover pan; what
     * it owes back is behind him, as it is after a building. */
    if (FollowCamWasCinema AND !cinema AND(FollowCamLoan & FOLLOW_CAM_LOAN_YAW)) {
        FollowCamLentPan = 0;
        FollowCamLentHeroBeta = ListObjet[NumObjFollow].Obj.Beta & 4095;
    }

    FollowCamWasCinema = cinema;
}

void FollowCamNoteScene(S32 exterior) {
    S32 cameOut = (exterior AND FollowCamWasIndoors);

    FollowCamWasIndoors = !exterior;

    /* Coming out of a building, what a shot owes back for the yaw is "behind the
     * hero", whatever pan it was lent at.
     *
     * The pan is an offset from his facing, and he comes out facing the other
     * way, so one that put the camera beside him going in puts it in front of
     * him coming out. That matters most for a pan the player set while the shot
     * over a door had the camera: it was made to look round that scene, the
     * zone lends it afresh as he steps back out, and returned as it stood it
     * left the camera in front of him for as long as he kept walking. Played by
     * the maintainer at the Tavern door, 159 degrees off for thirty seconds.
     *
     * Only what is owed changes. The angle on screen is the shot's until he
     * leaves its box, and a pan with no shot involved is not this function's
     * business: what a door does to that belongs to the scene change. */
    if (cameOut AND(FollowCamLoan & FOLLOW_CAM_LOAN_YAW)) {
        FollowCamLentPan = 0;
        FollowCamLentHeroBeta = ListObjet[NumObjFollow].Obj.Beta & 4095;
    }
}

/* The cfg keys this module owns. Declared in FOLLOWCAM.H, called by
 * CONFIG_FILE.CPP. Every clamp here sits in the same file as the arithmetic
 * that needs it: FollowCamManualHoldFrames' ceiling, for one, exists to keep
 * hold * 100 inside S32 in the manual-override fade. */
/* Every tunable this module owns, declared once. The cfg reader, the cfg writer
 * and the console all read this rather than naming a setting, so adding one is a
 * single row and its range travels with it to whichever surface writes it.
 *
 * Row order is the cfg's key order, which is user-visible: lba2.cfg is rewritten
 * in this order, and reordering rows would reorder every player's file.
 *
 * cam_follow has no key here. FollowCamera is persisted by CONFIG_FILE.CPP at its
 * own position in the file, apart from this block.
 *
 * A setting that switches on something the Auto camera did not do before gives
 * the value that switches it off, as SETTING_BEFORE. The camera fixtures start
 * from those values (`settings_before cam_`, CAM_PLAIN in camlib.sh) and switch
 * on only what they measure. A row with no such value says SETTING_BEFORE_NONE
 * and stays at its default in every fixture that does not set it; a cam_ row
 * that says neither fails scripts/ci/check-settings-before.py. */
static const T_SETTING FollowCamSettings[] = {
    {"FollowCamReengageFrames", NULL, "cam_recenter_delay", &FollowCamReengageFrames, SETTING_CLAMP,
     FOLLOW_CAM_REENGAGE_FRAMES_DEFAULT, 0, 600, NULL, NULL, NULL, NULL,
     "Frames before auto-cam re-centers after a manual pan", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"FollowCamDriftDivisor", NULL, "cam_recenter_drift", &FollowCamDriftDivisor, SETTING_CLAMP,
     FOLLOW_CAM_DRIFT_DIVISOR_DEFAULT, 1, 200, NULL, NULL, NULL, NULL,
     "Auto-cam re-center drift divisor (higher = gentler)", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"FollowCamSceneCarry", NULL, "cam_scene_carry", &FollowCamSceneCarry, SETTING_TRUTHY,
     FOLLOW_CAM_SCENE_CARRY_DEFAULT, 0, 1, NULL, NULL, NULL, NULL,
     "Auto cam: start behind the hero in a new outdoor scene, pitch kept", SETTING_RECORDED, SETTING_BEFORE(0)},
    {"FollowCamZoneSkip", NULL, "cam_zone_skip", &FollowCamZoneSkip, SETTING_TRUTHY,
     FOLLOW_CAM_ZONE_SKIP_DEFAULT, 0, 1, NULL, NULL, NULL, NULL,
     "Auto cam: leave scripted shots that only latch unfired while steering", SETTING_RECORDED, SETTING_BEFORE(0)},
    {"FollowCamObstruct", NULL, "cam_obstruct", &FollowCamObstruct, SETTING_TRUTHY,
     FOLLOW_CAM_OBSTRUCT_DEFAULT, 0, 1, NULL, NULL, NULL, NULL,
     "Auto cam: eased obstruction clearance in place of the classic search", SETTING_RECORDED, SETTING_BEFORE(0)},
    {"FollowCamSeePast", NULL, "cam_see_past", &FollowCamSeePast, SETTING_TRUTHY,
     FOLLOW_CAM_SEE_PAST_DEFAULT, 0, 1, NULL, NULL, NULL, NULL,
     "Auto cam: scenery that hides the hero turns see-through instead of tilting the camera over it", SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    {"FollowCamObstructHurryDivisor", NULL, "cam_obstruct_hurry", &FollowCamObstructHurryDivisor, SETTING_CLAMP,
     FOLLOW_CAM_OBSTRUCT_HURRY_DEFAULT, 1, FOLLOW_CAM_OBSTRUCT_EASE, NULL, NULL, NULL, NULL,
     "cam_obstruct: ease divisor while the hero is hidden (1 = cut, 10 = no hurry)", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"FollowCamGround", NULL, "cam_ground", &FollowCamGround, SETTING_TRUTHY,
     FOLLOW_CAM_GROUND_DEFAULT, 0, 1, NULL, NULL, NULL, NULL,
     "Auto cam: tilt up to keep the view out of the ground and over a hill in front of the hero", SETTING_RECORDED, SETTING_BEFORE(0)},
    /* The ceiling is a height the pitch's own limit makes meaningless long before, and keeps
     * clearance * 100 inside S32 where the manual-override fade scales it. */
    {"FollowCamGroundClearance", NULL, "cam_ground_clear", &FollowCamGroundClearance, SETTING_CLAMP,
     FOLLOW_CAM_GROUND_CLEARANCE_DEFAULT, 0, 20000, NULL, NULL, NULL, NULL,
     "cam_ground: keep the line from the eye to the hero this far above the ground", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"FollowCamManualHoldFrames", NULL, "cam_manual_hold", &FollowCamManualHoldFrames, SETTING_CLAMP,
     FOLLOW_CAM_MANUAL_HOLD_DEFAULT, 0, FOLLOW_CAM_MANUAL_HOLD_MAX, NULL, NULL, NULL, NULL,
     "cam_ground: frames its margin over a hill takes to come back after a manual camera nudge", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"FollowCamPitchZoom", NULL, "cam_pitch_zoom", &FollowCamPitchZoom, SETTING_TRUTHY,
     FOLLOW_CAM_PITCH_ZOOM_DEFAULT, 0, 1, NULL, NULL, NULL, NULL,
     "Auto cam: move in closer as the camera is tilted down to the ground, back out as it is raised", SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    {"FollowCamHoldAngle", NULL, "cam_hold_angle", &FollowCamHoldAngle, SETTING_TRUTHY,
     FOLLOW_CAM_HOLD_ANGLE_DEFAULT, 0, 1, NULL, NULL, NULL, NULL,
     "Hold the manual rotation (free camera); off = it comes back behind the hero as he walks (cam_world_return)", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"FollowCamZoneReturn", NULL, "cam_zone_return", &FollowCamZoneReturn, SETTING_TRUTHY,
     FOLLOW_CAM_ZONE_RETURN_DEFAULT, 0, 1, NULL, NULL, NULL, NULL,
     "Auto cam: give a scripted shot's yaw and pitch back when the hero leaves its box", SETTING_RECORDED, SETTING_BEFORE(0)},
    {"FollowCamZoneAnchor", NULL, "cam_zone_anchor", &FollowCamZoneAnchor, SETTING_TRUTHY,
     FOLLOW_CAM_ZONE_ANCHOR_DEFAULT, 0, 1, NULL, NULL, NULL, NULL,
     "Prototype: hold a latching shot's world yaw while the hero is inside its box", SETTING_RECORDED, SETTING_BEFORE(0)},
    {"FollowCamZoneHeight", NULL, "cam_zone_height", &FollowCamZoneHeight, SETTING_TRUTHY,
     FOLLOW_CAM_ZONE_HEIGHT_DEFAULT, 0, 1, NULL, NULL, NULL, NULL,
     "Auto cam: keep a scripted shot's eye off the ground (aim higher; raise the pitch over a hill)", SETTING_RECORDED, SETTING_BEFORE(0)},
    {"FollowCamZoneRelease", NULL, "cam_zone_release", &FollowCamZoneRelease, SETTING_TRUTHY,
     FOLLOW_CAM_ZONE_RELEASE_DEFAULT, 0, 1, NULL, NULL, NULL, NULL,
     "Auto cam: Center camera takes the view back from a scripted shot until the hero leaves its box", SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    {"FollowCamWorldAnchor", NULL, "cam_world_anchor", &FollowCamWorldAnchor, SETTING_TRUTHY,
     FOLLOW_CAM_WORLD_ANCHOR_DEFAULT, 0, 1, NULL, NULL, NULL, NULL,
     "Auto cam: hold the camera's world direction while the hero turns (off = it turns with him)", SETTING_RECORDED, SETTING_BEFORE(0)},
    {"FollowCamWorldReturn", NULL, "cam_world_return", &FollowCamWorldReturn, SETTING_CLAMP,
     FOLLOW_CAM_WORLD_RETURN_DEFAULT, 0, FOLLOW_CAM_WORLD_RETURN_MAX, NULL, NULL, NULL, NULL,
     "cam_world_anchor with cam_hold_angle 0: units walked forward that pace the return behind the hero (0 = none)", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"FollowCamWorldLeash", NULL, "cam_world_leash", &FollowCamWorldLeash, SETTING_CLAMP,
     FOLLOW_CAM_WORLD_LEASH_DEFAULT, 0, FOLLOW_CAM_WORLD_LEASH_MAX, NULL, NULL, NULL, NULL,
     "In place of cam_world_return: turn toward where the hero heads, % of the pace of being towed by him (0 = off)", SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    {"FollowCamEaseMs", NULL, "cam_ease_ms", &FollowCamEaseMs, SETTING_CLAMP,
     FOLLOW_CAM_EASE_MS_DEFAULT, 0, FOLLOW_CAM_EASE_MS_MAX, NULL, NULL, NULL, NULL,
     "Auto cam: time constant of the turn behind the hero, ms (0 = per-frame lerp, 300 = retail)", SETTING_RECORDED, SETTING_BEFORE(0)},
    {"FollowCamTargetMs", NULL, "cam_target_ms", &FollowCamTargetMs, SETTING_CLAMP,
     FOLLOW_CAM_TARGET_MS_DEFAULT, 0, FOLLOW_CAM_EASE_MS_MAX, NULL, NULL, NULL, NULL,
     "Auto cam: time constant of the look-at point trailing the hero, ms (0 = pinned to him, 300 = retail)", SETTING_RECORDED, SETTING_BEFORE(0)},
    {"FollowCamShotBlendMs", NULL, "cam_shot_blend_ms", &FollowCamShotBlendMs, SETTING_CLAMP,
     FOLLOW_CAM_SHOT_BLEND_MS_DEFAULT, 0, FOLLOW_CAM_SHOT_BLEND_MS_MAX, NULL, NULL, NULL, NULL,
     "Auto cam and interior follow: blend into and out of a scripted shot or camera zone over this many ms (0 = cut)", SETTING_RECORDED, SETTING_BEFORE(0)},
    {"FollowCamSignBlendMs", NULL, "cam_sign_blend_ms", &FollowCamSignBlendMs, SETTING_CLAMP,
     FOLLOW_CAM_SIGN_BLEND_MS_DEFAULT, 0, FOLLOW_CAM_SHOT_BLEND_MS_MAX, NULL, NULL, NULL, NULL,
     "Auto cam: blend back from the shot a sign shows over this many ms (0 = as cam_shot_blend_ms)", SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    {"FollowCamTextGlide", NULL, "cam_text_glide", &FollowCamTextGlide, SETTING_CLAMP,
     FOLLOW_CAM_TEXT_GLIDE_DEFAULT, 0, 1, NULL, NULL, NULL, NULL,
     "Auto cam: glides go on behind a text, and a sign's shot is glided into (0 = they wait, and it cuts)", SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    {"FollowCamCenterBlendMs", NULL, "cam_center_blend_ms", &FollowCamCenterBlendMs, SETTING_CLAMP,
     FOLLOW_CAM_CENTER_BLEND_MS_DEFAULT, 0, FOLLOW_CAM_SHOT_BLEND_MS_MAX, NULL, NULL, NULL, NULL,
     "Auto cam: glide behind the hero over this many ms on Center camera (0 = cut)", SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* cvar only, and it must stay that way. FollowCamera's cfg row lives in
       CONFIG_FILE.CPP's table, which reads it with the legacy AutoCameraCenter
       fallback and its own rule; giving this row a key would read the same
       global twice under two rules, and this table runs last. */
    /* The interior half (SIN). Unlike the exterior switch below it has a key here: nothing reads it
       at boot, so this row is how it reaches lba2.cfg. Off by default, and off is the classic margin
       camera. Recorded: it moves Start*Cube, which saves carry. */
    {"FollowCameraInterior", NULL, "cam_interior", &FollowCamInterior, SETTING_TRUTHY,
     FOLLOW_CAM_INTERIOR_DEFAULT, 0, 1, NULL, NULL, NULL, NULL,
     "Interior camera follows the player (1) or stays classic (0)", SETTING_RECORDED, SETTING_BEFORE(0)},
    /* The right stick writes it too (FollowCamIsoStick). */
    {"FollowCamInteriorLook", NULL, "cam_interior_look", &FollowCamInteriorLook, SETTING_OR_DEFAULT,
     FOLLOW_CAM_INTERIOR_LOOK_DEFAULT, FOLLOW_CAM_LOOK_MIDDLE, FOLLOW_CAM_LOOK_BOTTOM_RIGHT, NULL, NULL, NULL, NULL,
     "Interior follow: look at Twinsen (0), or toward the top left (1), top right (2), bottom left (3) or bottom right (4)",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* No value from before here: it is on FollowCamera's row, which has no console name, so
       `settings_before cam_` keeps the Auto camera on and only `settings_before` with no
       prefix turns it off. */
    {NULL, NULL, "cam_follow", &FollowCamera, SETTING_TRUTHY, FALSE, 0, 1, NULL, NULL, NULL, NULL,
     "Auto camera (third-person follow) enable", SETTING_RECORDED, SETTING_BEFORE_NONE},
};
#define FOLLOW_CAM_SETTING_COUNT ((S32)(sizeof(FollowCamSettings) / sizeof(FollowCamSettings[0])))

/* Which camera defaults an lba2.cfg was written under. v0.13.2 wrote every row,
 * so its players' files hold its defaults as if chosen; marker 1 moves those
 * still at them to the defaults the Auto camera has had since. */
#define FOLLOW_CAM_DEFAULTS_MARKER "FollowCamDefaults"
#define FOLLOW_CAM_DEFAULTS_VERSION 1

static const T_SETTING_DEFAULT_MOVE FollowCamDefaultMoves[] = {
    {"FollowCamWorldAnchor", 0, 1},
    {"FollowCamHoldAngle", 1, 1},
    {"FollowCamShotBlendMs", 600, 1},
};

void FollowCam_ReadConfig(void) {
    S32 moved;

    Settings_ReadConfig(FollowCamSettings, FOLLOW_CAM_SETTING_COUNT);
    moved = Settings_MoveDefaults(FollowCamSettings, FOLLOW_CAM_SETTING_COUNT, FOLLOW_CAM_DEFAULTS_MARKER,
                                  FOLLOW_CAM_DEFAULTS_VERSION, FollowCamDefaultMoves,
                                  (S32)(sizeof(FollowCamDefaultMoves) / sizeof(FollowCamDefaultMoves[0])));
    if (moved > 0)
        Log_Info("[cam] lba2.cfg held %d Auto camera setting(s) at an older default: moved to the current one "
                 "(world anchor %d, hold angle %d, shot blend %d ms)",
                 moved, FollowCamWorldAnchor, FollowCamHoldAngle, FollowCamShotBlendMs);
}

void FollowCam_WriteConfig(void) {
    Settings_WriteConfig(FollowCamSettings, FOLLOW_CAM_SETTING_COUNT);
    DefFileBufferWriteValue(FOLLOW_CAM_DEFAULTS_MARKER, FOLLOW_CAM_DEFAULTS_VERSION);
}

void FollowCam_RegisterCvars(void) {
    Settings_RegisterCvars(FollowCamSettings, FOLLOW_CAM_SETTING_COUNT);
}

const T_SETTING *FollowCam_Settings(S32 *count) {
    *count = FOLLOW_CAM_SETTING_COUNT;
    return FollowCamSettings;
}

/* The console commands this module owns, registered from Console_RegisterAll
 * beside its cvars.
 *
 * camnudge is not here. It writes DbgCamNudge*, which EXTFUNC.CPP's manual
 * camera path consumes, so it belongs to that path and stays with the other
 * bus state until that path has a module of its own. */
/* camtrace <0|1>: log the Auto-camera angle state on every follow-cam update, so a headless run can
   show frame by frame what the camera did while the hero turned and the player orbited. */
static void cmd_camtrace(int argc, const char *argv[]) {
    if (argc >= 2)
        DbgCamTrace = atoi(argv[1]) ? 1 : 0;
    Console_Print("camtrace: %s", DbgCamTrace ? "ON" : "OFF");
}

void FollowCam_RegisterCommands(void) {
    Console_RegisterCommandEx("camtrace", cmd_camtrace, "Log the Auto-camera angle state each update",
                              "camtrace <0|1>",
                              "Logs hero Beta, AddBetaCam, BetaCam and its target, the re-engage "
                              "countdown and the manual-orbit flag on every follow-cam update.");
}

/* What this file remembers across a load. A value the load sets is not here: the file's
 * own angles, and what FollowCamForgetLoan, FollowCamIsoGlideReset and the frame's first
 * placement of the view put back to a start of their own.
 *
 * A recording holds these by position, and every one ever made has to stay readable: a new
 * value goes at the end, and none is moved or taken out. */
static S32 FollowCamUnusedState[2]; /* the places of two values the camera has no more */
static S32 *const FollowCamUnsaved[] = {
    &FollowCamBaseDist,
    &FollowCamEffectiveDist,
    &FollowCamTargetBeta,
    &FollowCamReengageDelay,
    &FollowCamManualHold,
    &FollowCamPrevHeroX,
    &FollowCamPrevHeroY,
    &FollowCamPrevHeroZ,
    &FollowCamPrevHeroBeta,
    &FollowCamPrevAddBeta,
    &FollowCamPrevBaseDist,
    &FollowCamPrevAlphaCam,
    &FollowCamUnusedState[0],
    &FollowCamUnusedState[1],
    &FollowCamObstructExtra,
    &FollowCamObstructTarget,
    &FollowCamObstructSnap,
    &FollowCamObstructHurrying,
    &FollowCamObstructFloor,
    &FollowCamObstructFloorX,
    &FollowCamObstructFloorZ,
    &FollowCamAnchorHeroBeta,
    &FollowCamWorldReturnCarry,
    &FollowCamWasIndoors,
    &FollowCamWasCinema,
    &FollowCamShown.X,
    &FollowCamShown.Y,
    &FollowCamShown.Z,
    &FollowCamShown.Alpha,
    &FollowCamShown.Beta,
    &FollowCamShown.Gamma,
    &FollowCamShown.Dist,
    &FollowCamShownCube,
    &FollowCamShownLive,
    &FollowCamShownIsland,
    &FollowCamShownMapX,
    &FollowCamShownMapY,
    &FollowCamObstructAsk,
    &FollowCamObstructClimb,
    &FollowCamObstructFailed,
    &FollowCamObstructFailedBeta,
    &FollowCamLost,
    (S32 *)&FollowCamLostSince,
    (S32 *)&FollowCamLostLast,
    &FollowCamLostTurned,
    &FollowCamArmPitched,
    &FollowCamIsoStickCorner,
};

S32 *FollowCam_UnsavedState(S32 i) {
    if (i < 0 OR i >= (S32)(sizeof FollowCamUnsaved / sizeof FollowCamUnsaved[0]))
        return NULL;
    return FollowCamUnsaved[i];
}
