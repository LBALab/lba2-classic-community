#include "OBJ_INTERP.H"
#include "FOLLOWCAM.H"       // the view between two steps
#include "PERSO.H"           // SceneFreeze_IsOn
#include "RAIN.H"            // KeepImpactRain
#include <3D/RENDERINTERP.H> // the arithmetic
#include <ANIM/INTFRAME.H>   // ObjectSetInterFrame
#include <SYSTEM/TIMER.H>    // the clock, and the end of the last step
#include <stddef.h>
#include <string.h>

S32 RenderInterp = FALSE;

// What one step can be, in world units. A run is about 65 of them and a long fall 200. Two bricks is
// farther than anything travels: he was put there. So was one who starts a new animation more than a
// run away, as at a ledge he catches. Nor does anything turn 45 degrees in a step.
#define OBJINTERP_JUMP 1024
#define OBJINTERP_ANIM_JUMP 128
#define OBJINTERP_TURN 512

#define OBJINTERP_GROUPS 30 // T_OBJ_3D's CurrentFrame

typedef struct {
    S32 X, Y, Z;
    S32 Alpha, Beta, Gamma;
    S32 Body, Anim; // their numbers
    U32 NbGroups;   // of the pose, 0 for none
    T_GROUP_INFO Pose[OBJINTERP_GROUPS];
} T_INTERP_STATE;

static T_INTERP_STATE s_state[2][MAX_OBJETS]; // after the last two steps
static S32 s_cur = 0;                         // which of the two is the last step's
static S32 s_known = 0;                       // the objects the last step noted, 0 for none
static U32 s_stepRef = 0;                     // the clock at the end of that step
static U8 s_snap[MAX_OBJETS];                 // ObjInterp_Snap since the last step
static S32 s_held = FALSE;                    // nothing is drawn between until the next step

static T_OBJET *s_objs = NULL; // the actors Apply was given, for the frame
static S32 s_nbObjs = 0;
static S32 s_drawing = FALSE;             // between Apply and Restore, on a frame drawn between two steps
static S32 s_hidden = FALSE;              // ObjInterp_NoteHidden on that frame
static S32 s_flagflip = 0;                // the redraw the frame asked for
static U32 s_num, s_den;                  // how far between the two
static T_INTERP_STATE s_true[MAX_OBJETS]; // what Apply and PoseApply wrote over
static U8 s_applied[MAX_OBJETS];          // s_true holds the object's place
static U8 s_posed[MAX_OBJETS];            // and its pose

static S32 far_apart(S32 a, S32 b, S32 reach) {
    return a - b > reach OR b - a > reach;
}

static S32 turned_far(S32 a, S32 b) {
    S32 d = (b - a) & 4095;

    return d > OBJINTERP_TURN AND d < 4096 - OBJINTERP_TURN;
}

static S32 moved_far(const T_INTERP_STATE *a, const T_INTERP_STATE *b, S32 reach) {
    return far_apart(a->X, b->X, reach) OR far_apart(a->Y, b->Y, reach) OR far_apart(a->Z, b->Z, reach);
}

// Whether an object went from one to the other, or was put there.
static S32 travelled(const T_INTERP_STATE *a, const T_INTERP_STATE *b, S32 sprite) {
    if (moved_far(a, b, OBJINTERP_JUMP))
        return FALSE;
    if (sprite)
        return TRUE;          // its number is a picture's and its angles are not drawn: a door's Beta is the way it slides
    return a->Body == b->Body // another body, in a vehicle or out of one, stands where it is
                      AND(a->Anim == b->Anim OR !moved_far(a, b, OBJINTERP_ANIM_JUMP)) AND !turned_far(a -> Alpha, b->Alpha)
                          AND !turned_far(a->Beta, b->Beta) AND !turned_far(a->Gamma, b->Gamma);
}

static void note_place(T_INTERP_STATE *s, const T_OBJ_3D *obj) {
    s->X = obj->X;
    s->Y = obj->Y;
    s->Z = obj->Z;
    s->Alpha = obj->Alpha;
    s->Beta = obj->Beta;
    s->Gamma = obj->Gamma;
    s->Body = (S32)obj->Body.Num;
    s->Anim = (S32)obj->Anim.Num;
}

static S32 same_place(const T_INTERP_STATE *s, const T_OBJ_3D *obj) {
    return s->X == obj->X AND s->Y == obj->Y AND s->Z == obj->Z AND s->Alpha == obj->Alpha AND s->Beta == obj->Beta AND s->Gamma == obj->Gamma;
}

static void set_place(T_OBJ_3D *obj, const T_INTERP_STATE *s) {
    obj->X = s->X;
    obj->Y = s->Y;
    obj->Z = s->Z;
    obj->Alpha = s->Alpha;
    obj->Beta = s->Beta;
    obj->Gamma = s->Gamma;
}

// The pose AffOneObject would draw now. It is worked out on a copy: the object's own CurrentFrame is
// what the next animation starts from, and it changes when the object is drawn. Only for one that was
// on the last frame, since the others are not drawn.
static void note_pose(T_INTERP_STATE *s, const T_OBJET *ptrobj) {
    s->NbGroups = 0;
    if ((ptrobj->Flags & SPRITE_3D) OR ptrobj->Obj.Body.Num == -1 OR !(ptrobj->WorkFlags & WAS_DRAWN))
        return;

    T_OBJ_3D obj = ptrobj->Obj;

    if (!(ptrobj->WorkFlags & MANUAL_INTER_FRAME))
        ObjectSetInterFrame(&obj);
    if (obj.NbGroups > OBJINTERP_GROUPS)
        return;
    s->NbGroups = obj.NbGroups;
    memcpy(s->Pose, obj.CurrentFrame, sizeof(s->Pose));
}

void ObjInterp_Reset(void) {
    s_known = 0;
    s_held = FALSE;
    memset(s_snap, 0, sizeof(s_snap));
    FollowCamBetweenReset();
}

void ObjInterp_Snap(S32 i) {
    s_snap[i] = TRUE;
}

void ObjInterp_Step(const T_OBJET *objs, S32 nb, S32 follow, S32 leaving) {
    S32 i, cut, hold;

    if (!RenderInterp) {
        s_known = 0;
        FollowCamBetweenHold();
        return;
    }

    // AffScene does more with where an actor is than draw him there on two occasions: a thing he throws
    // starts at a point of his body as it is displayed, and the autosave of a new scene is written from
    // in there. Nothing is drawn between two steps until the next step then.
    hold = leaving;
    for (i = 0; i < nb; i++) {
        if (objs[i].WorkFlags & WAIT_COORD)
            hold = TRUE;
    }

    s_cur ^= 1;
    for (i = 0; i < nb; i++) {
        const T_OBJET *ptrobj = &objs[i];
        T_INTERP_STATE *cur = &s_state[s_cur][i];
        T_INTERP_STATE *prev = &s_state[s_cur ^ 1][i];

        note_place(cur, &ptrobj->Obj);
        note_pose(cur, ptrobj);

        if (hold OR i >= s_known OR s_snap[i] OR !travelled(prev, cur, ptrobj->Flags & SPRITE_3D)) {
            *prev = *cur;
            s_snap[i] = TRUE;
        }
    }

    cut = s_snap[follow];
    memset(s_snap, 0, sizeof(s_snap));
    s_known = nb;
    s_held = FALSE;
    s_stepRef = LastSimRefHR;
    FollowCamBetweenStep(cut);
}

// Whether this frame is drawn between two steps at all, and how far.
static S32 between_now(S32 dt) {
    if (!RenderInterp OR dt <= 0 OR s_known != s_nbObjs OR s_held OR SceneFreeze_IsOn())
        return FALSE;
    // The clock was set back or forward without a step: what has been gone since is not known.
    if (LastSimRefHR != s_stepRef)
        return FALSE;
    // A pinned clock that goes by whole steps (--fixed-dt 16, a recording, a replay) has no frame
    // between two of them.
    if (Timer_FixedDtActive() AND Timer_FixedDtValue() % dt == 0)
        return FALSE;

    s_num = Render_InterpNum(TimerRefHR, LastSimRefHR, dt);
    s_den = (U32)dt;
    return s_num < s_den;
}

S32 ObjInterp_Apply(T_OBJET *objs, S32 nb, S32 follow, S32 dt, S32 flagflip) {
    S32 i;

    s_objs = objs;
    s_nbObjs = nb;
    s_flagflip = flagflip;
    s_hidden = FALSE;
    s_drawing = between_now(dt);

    for (i = 0; s_drawing AND i < nb; i++) {
        T_OBJ_3D *obj = &objs[i].Obj;
        T_INTERP_STATE *prev = &s_state[s_cur ^ 1][i];
        T_INTERP_STATE *cur = &s_state[s_cur][i];

        // An actor baked into the background is part of it.
        if (objs[i].Flags & OBJ_BACKGROUND)
            continue;
        // Something moved him since the step, a console order or a script's own loop: he is there now.
        if (!same_place(cur, obj)) {
            note_place(cur, obj);
            *prev = *cur;
            if (i == follow)
                FollowCamBetweenHold();
            continue;
        }
        if (same_place(prev, obj) AND !cur->NbGroups)
            continue;

        note_place(&s_true[i], obj);
        s_applied[i] = TRUE;
        obj->X = Render_LerpCoord(prev->X, cur->X, s_num, s_den);
        obj->Y = Render_LerpCoord(prev->Y, cur->Y, s_num, s_den);
        obj->Z = Render_LerpCoord(prev->Z, cur->Z, s_num, s_den);
        obj->Alpha = Render_LerpAngle(prev->Alpha, cur->Alpha, s_num, s_den);
        obj->Beta = Render_LerpAngle(prev->Beta, cur->Beta, s_num, s_den);
        obj->Gamma = Render_LerpAngle(prev->Gamma, cur->Gamma, s_num, s_den);
    }

    if (!s_drawing)
        s_num = s_den = 1;
    if (!FollowCamBetweenPlace(s_num, s_den, flagflip == AFF_ALL_FLIP) OR flagflip == AFF_ALL_FLIP)
        return flagflip;

    KeepImpactRain = TRUE; // the view moves on, the splashes stay, as when the camera itself moves
    return AFF_ALL_FLIP;
}

S32 ObjInterp_Restore(S32 *flagflip) {
    S32 i;

    for (i = 0; i < s_nbObjs; i++) {
        if (s_applied[i])
            set_place(&s_objs[i].Obj, &s_true[i]);
        s_applied[i] = FALSE;
    }
    FollowCamBetweenDone();
    s_drawing = FALSE;
    if (!s_hidden)
        return FALSE;

    // Drawn where everything is now, and so until the next step: the view may move for it.
    s_hidden = FALSE;
    s_held = TRUE;
    FollowCamBetweenHold();
    *flagflip = s_flagflip;
    if (FollowCamBetweenPlace(1, 1, s_flagflip == AFF_ALL_FLIP) AND s_flagflip != AFF_ALL_FLIP) {
        KeepImpactRain = TRUE;
        *flagflip = AFF_ALL_FLIP;
    }
    return TRUE;
}

S32 ObjInterp_TruePos(S32 i, S32 *pos) {
    if (!s_applied[i])
        return FALSE;
    pos[0] = s_true[i].X;
    pos[1] = s_true[i].Y;
    pos[2] = s_true[i].Z;
    return TRUE;
}

void ObjInterp_PoseApply(S32 i) {
    const T_INTERP_STATE *prev = &s_state[s_cur ^ 1][i];
    const T_INTERP_STATE *cur = &s_state[s_cur][i];
    T_OBJ_3D *obj;
    U32 g;

    if (!s_applied[i])
        return;
    obj = &s_objs[i].Obj;
    if (!cur->NbGroups OR cur->NbGroups != prev->NbGroups OR cur->NbGroups != obj->NbGroups)
        return;

    memcpy(s_true[i].Pose, obj->CurrentFrame, sizeof(s_true[i].Pose));
    s_posed[i] = TRUE;
    // Every group but the body's own, which has no entry (ObjectSetInterFrame).
    for (g = 0; g + 1 < cur->NbGroups; g++) {
        const T_GROUP_INFO *a = &prev->Pose[g];
        const T_GROUP_INFO *b = &cur->Pose[g];
        T_GROUP_INFO *out = &obj->CurrentFrame[g];

        if (a->Type != b->Type)
            continue;
        if (b->Type == TYPE_ROTATE) {
            out->Alpha = (S16)Render_LerpAngle(a->Alpha, b->Alpha, s_num, s_den);
            out->Beta = (S16)Render_LerpAngle(a->Beta, b->Beta, s_num, s_den);
            out->Gamma = (S16)Render_LerpAngle(a->Gamma, b->Gamma, s_num, s_den);
        } else {
            out->Alpha = (S16)Render_LerpCoord(a->Alpha, b->Alpha, s_num, s_den);
            out->Beta = (S16)Render_LerpCoord(a->Beta, b->Beta, s_num, s_den);
            out->Gamma = (S16)Render_LerpCoord(a->Gamma, b->Gamma, s_num, s_den);
        }
    }
}

void ObjInterp_PoseRestore(S32 i) {
    if (!s_posed[i])
        return;
    memcpy(s_objs[i].Obj.CurrentFrame, s_true[i].Pose, sizeof(s_true[i].Pose));
    s_posed[i] = FALSE;
}

S32 ObjInterp_NoteHidden(void) {
    if (!s_drawing)
        return FALSE;
    s_hidden = TRUE;
    return TRUE;
}
