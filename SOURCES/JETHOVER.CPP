#include "C_EXTERN.H"

#include "INPUT.H"
#include "JETHOVER.H"
#include "SETTINGS.H"

/* See JETHOVER.H. */

S32 JetpackHover = FALSE;

static const T_SETTING JetHoverSettings[] = {
    {"JetpackHover", NULL, "jetpack_hover", &JetpackHover, SETTING_TRUTHY, FALSE, 0, 1, NULL, NULL, NULL, NULL,
     "Flying with the Protopack or Super Jetpack, the behaviour action key hovers on the spot; again ends it",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
};
#define JET_HOVER_SETTING_COUNT ((S32)(sizeof(JetHoverSettings) / sizeof(JetHoverSettings[0])))

void JetHover_ReadConfig(void) {
    Settings_ReadConfig(JetHoverSettings, JET_HOVER_SETTING_COUNT);
}

void JetHover_WriteConfig(void) {
    Settings_WriteConfig(JetHoverSettings, JET_HOVER_SETTING_COUNT);
}

void JetHover_RegisterCvars(void) {
    Settings_RegisterCvars(JetHoverSettings, JET_HOVER_SETTING_COUNT);
}

const T_SETTING *JetHover_Settings(S32 *count) {
    *count = JET_HOVER_SETTING_COUNT;
    return JetHoverSettings;
}

static S32 Hovering = FALSE;
static S32 OnTheSpot = FALSE;
/* The key as the last step had it. Not LastInput: DoDir writes that from an
   Input the code below has changed. */
static S32 ActionDown = TRUE;
static S32 ActionTaken = FALSE; /* the press being held switched the hover */
static S32 LastProto = 0;       /* TimerProto as the last step had it */

void JetHover_Reset(void) {
    Hovering = FALSE;
    OnTheSpot = FALSE;
    ActionDown = TRUE;
    ActionTaken = FALSE;
}

/* The two packs fly in the walk's animation; the Super Jetpack has another for
   coming down to its level. */
static S32 Flying(const T_OBJET *ptrobj) {
    if (ptrobj->Move != MOVE_MANUAL)
        return FALSE;
    if (Comportement == C_JETPACK)
        return ptrobj->GenAnim == GEN_ANIM_MARCHE OR ptrobj->GenAnim == GEN_ANIM_ARRIMAGE;
    return Comportement == C_PROTOPACK AND ptrobj->GenAnim == GEN_ANIM_MARCHE;
}

void JetHover_Steer(void) {
    S32 action = (Input & I_ACTION_M) != 0;

    if (!JetpackHover) {
        JetHover_Reset();
        return;
    }

    OnTheSpot = FALSE;

    /* A screen opened in flight sets TimerProto as it closes. The key that closed
       it can still be down (Space leaves the pause), and is no press here. */
    if (TimerProto != LastProto) {
        LastProto = TimerProto;
        ActionDown = TRUE;
    }

    if (!Flying(&ListObjet[NUM_PERSO])) {
        Hovering = FALSE;
    } else if (action AND !ActionDown) {
        Hovering = !Hovering;
        ActionTaken = TRUE;
    }

    ActionDown = action;
    if (!action)
        ActionTaken = FALSE;

    /* Held, the key would talk and search (Protopack) or fly him on ahead with
       Forward up (Super Jetpack). */
    if (ActionTaken)
        Input &= ~I_ACTION_M;

    if (Hovering AND !(Input & I_UP)) {
        OnTheSpot = TRUE;
        /* With Forward, the dodge key is a dodge ahead. */
        Input &= ~I_ESQUIVE;
        Input |= I_UP;
    }
}

S32 JetHover_OnTheSpot(void) {
    S32 spot = OnTheSpot;

    OnTheSpot = FALSE;
    return spot;
}
