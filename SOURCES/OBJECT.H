#ifndef OBJECT_H
#define OBJECT_H

#define GivePtrObjFix(index) HQR_Get(HQR_ObjFix, index)
#define GivePtrSample(index, sizeOut) HQR_Get(HQR_Samples, index, sizeOut)

extern Func_TransNumPtr GivePtrAnim;
extern Func_TransNumPtr GivePtrBody;

/*--------------------------------------------------------------------------*/
extern void InitSysText(void);
/*--------------------------------------------------------------------------*/
extern void InitObject(U8 numobj);
/*--------------------------------------------------------------------------*/
extern void StartInitObj(U8 numobj);
/*--------------------------------------------------------------------------*/
extern void StartInitAllObjs(void);
/*--------------------------------------------------------------------------*/
extern void RestartMecaPingouin(void);
extern void ForgetMecaPingouinCounter(void);
/*--------------------------------------------------------------------------*/
extern void LoadFicPerso(void);
/*--------------------------------------------------------------------------*/
extern void InitPerso(void);
/*--------------------------------------------------------------------------*/
extern void UseOneClover(void);
/*--------------------------------------------------------------------------*/
extern void SetComportement(U8 comportement);
/*--------------------------------------------------------------------------*/
extern void RestartPerso(void);
/*--------------------------------------------------------------------------*/
extern void ClearVarsCube(void);
/*--------------------------------------------------------------------------*/
extern void ClearFoudre(void);
/*--------------------------------------------------------------------------*/
extern void ClearScene(void);
/*--------------------------------------------------------------------------*/
extern void InitLoadedGame(void);
extern void InitLoadedObjs(void);
/*--------------------------------------------------------------------------*/
extern void LoadFile3dObjects(void);
/*--------------------------------------------------------------------------*/
extern void ChangeCube(void);
/*--------------------------------------------------------------------------*/
extern void HitObj(U8 numhitter, U8 num, S32 hitforce, S32 beta);
/*--------------------------------------------------------------------------*/
extern void FoudroieObj(U8 numhitter, U8 num, S32 armure);
/*--------------------------------------------------------------------------*/
extern S32 CheckZvOnZv(U8 numobj, U8 numobjt);
/*--------------------------------------------------------------------------*/
extern S32 CheckObjCol(U8 numobj);
/*--------------------------------------------------------------------------*/
extern U8 IsObjCol(U8 numobj);
/*--------------------------------------------------------------------------*/
extern void CheckCarrier(U8 numobj);
/*--------------------------------------------------------------------------*/
extern S32 CheckValidObjPos(U8 numobj, U8 owner);
/*--------------------------------------------------------------------------*/
extern void PosObjetAroundAnother(U8 numsrc, U8 numtopos);
/*--------------------------------------------------------------------------*/
extern U8 ChoiceHeroBody(U8 genbody);
/*--------------------------------------------------------------------------*/
extern void InitBody(U8 gennewbody, U8 numobj);
/*--------------------------------------------------------------------------*/
extern void InitSprite(S32 newsprite, T_OBJET *numobj);
/*--------------------------------------------------------------------------*/
extern void SetAnim(U8 numobj, U16 anim);
/*--------------------------------------------------------------------------*/
extern S32 InitAnim(U16 gennewanim, U8 flag, U8 numobj);
/*--------------------------------------------------------------------------*/
extern Func_ReajustPos ReajustPos;
/*--------------------------------------------------------------------------*/
extern void ReceptionObj(void);
/*--------------------------------------------------------------------------*/
extern void DoCornerReajust(S32 nx, S32 ny, S32 nz);
/*--------------------------------------------------------------------------*/
extern S32 DoCornerReajustTwinsen(S32 nx, S32 ny, S32 nz);
/*--------------------------------------------------------------------------*/
extern S32 CheckCarryBy(U8 numobj);
/*--------------------------------------------------------------------------*/
extern S32 GereCodesJeu(U8 numobj);
/*--------------------------------------------------------------------------*/
extern void GereObjAnim(U8 numobj);
/*--------------------------------------------------------------------------*/
extern Func_DoAnim DoAnim;
/*--------------------------------------------------------------------------*/
extern void ManualRealAngle(T_OBJET *ptrobj);
/*--------------------------------------------------------------------------*/
extern void ClearRealAngle(T_OBJET *ptrobj);
/*--------------------------------------------------------------------------*/
/* Lock-on (LOCKON.H): the object Twinsen is locked on, or LOCKON_NONE; and what an
   object is to a press of its key now, with its distance unless it is LOCKON_NEVER. */
enum {
    LOCKON_CAN,   /* it can be taken */
    LOCKON_NEVER, /* not there, dead, a sprite, or one Twinsen's blows do nothing to */
    LOCKON_TOO_FAR,
    LOCKON_BEHIND, /* more than a quarter turn from where he faces */
    LOCKON_HIDDEN  /* the scenery is between them */
};
extern S32 LockOnTarget(void);
extern S32 LockOnTest(S32 num, S32 *dist);
/* Whether an object's Life script, as it last ran, asked if Twinsen hit it. */
extern void LockOnAsked(S32 num, S32 asked);
/*--------------------------------------------------------------------------*/
extern void ThrowMecaPingouin(void);
/*--------------------------------------------------------------------------*/
extern void ExplodeMecaPingouin(void);
/*--------------------------------------------------------------------------*/
extern void DoDir(U8 numobj);
/*--------------------------------------------------------------------------*/
extern void ResetCinemaMode(void);
/*--------------------------------------------------------------------------*/
extern void FixeCinemaMode(S32 flagflip);
/*--------------------------------------------------------------------------*/
extern void RestoreCinemaMode(void);
/*--------------------------------------------------------------------------*/
extern void InsertChainBeforeEntry(S32 list0, T_SORT *pt0, S32 list1, T_SORT *pt1);
/*--------------------------------------------------------------------------*/
extern void InsertChainAfterEntry(S32 list0, T_SORT *pt1);
/*--------------------------------------------------------------------------*/
extern Func_TreeInsert TreeInsert2;
/*--------------------------------------------------------------------------*/
extern S32 AffOneObject(T_SORT *pt);
/*--------------------------------------------------------------------------*/
extern void AffScene(S32 flagflip);
/*--------------------------------------------------------------------------*/
/* Scene knockout, the `hide` console verb: what AffScene leaves out of the
   frame, for comparing a frame with and without one part of it (the parts a
   draw owns). Objects, extras and flows by number, or all of a kind with
   n = -1; shadows and rain as a whole, with n = -1. Not saved. */
enum {
    SCENE_HIDE_OBJ,
    SCENE_HIDE_EXTRA,
    SCENE_HIDE_FLOW,
    SCENE_HIDE_SHADOW,
    SCENE_HIDE_RAIN,
    SCENE_HIDE_KINDS
};
/* FALSE for a number out of range. Showing one part of a hidden kind keeps
   the rest hidden. */
extern S32 SceneHide_Set(S32 kind, S32 n, S32 on);
extern S32 SceneHide_Is(S32 kind, S32 n);
extern void SceneHide_Clear(void);
/* What the last AffScene put in its sort tree, kind and number in draw
   order, for `scenelist`. */
#define SCENE_LIST_MAX 256
typedef struct {
    U8 Kind; /* SCENE_HIDE_OBJ, _EXTRA or _FLOW */
    S16 Num;
} T_SCENE_ITEM;
extern const T_SCENE_ITEM *SceneList_Get(S32 *count);
/* One line for item i: kind, number and what tells it apart (body, position). */
extern void SceneList_Describe(S32 i, char *buf, S32 size);
/* Scene staging, the `spawn` console verb: a flow (particles, by its number
   in the game data) started `age` ms ago, so a frozen frame shows it in
   flight, or an extra holding one sprite. Return the flow's or extra's
   number, or -1 when the number is not in the data or no slot is free; a
   flow returns -2 when `age` is past its whole flight. */
extern S32 SceneStage_Flow(S32 num, S32 x, S32 y, S32 z, S32 beta, S32 owner, S32 age);
extern S32 SceneStage_Extra(S32 sprite, S32 x, S32 y, S32 z);
/* Move (x, z) along the ground: behind further from the camera, aside
   square to that (to the right on screen). */
extern void SceneStage_FromCamera(S32 *x, S32 *z, S32 behind, S32 aside);
/*--------------------------------------------------------------------------*/
extern void SetZoneCamera(T_ZONE *ptrz);
/* FALSE once the camera has been recentred for a followed object drawn fully hidden, until
   the object is seen again: one recentre for each time it goes out of sight. */
extern S32 TestNumObjFollow;
/*--------------------------------------------------------------------------*/
extern void CheckZoneSce(T_OBJET *ptrobj, U8 numobj);
/*--------------------------------------------------------------------------*/
extern void CheckBuggyZoneGiver(T_OBJET *ptrobj);
/*--------------------------------------------------------------------------*/

#endif // OBJECT_H
