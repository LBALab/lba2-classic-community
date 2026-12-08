#include "C_EXTERN.H"
#include "SAVEGAME.H"
#include "SCENEKEEP.H"
#include "SETTINGS.H"

#include <SYSTEM/LE.H> /* ReadLE_S16: a script's size */
#include <SYSTEM/LOG.H>

#include <stdlib.h>
#include <string.h>

/* See SCENEKEEP.H. */

S32 SceneKeep = 0;

/* Room to write one scene's part of a save. A whole save's context, of which it
   is a part, fits a valid-position snapshot (VALIDPOS.H), so twice that is not
   reached; a scene that did would be logged and not kept. */
#define SCENE_KEEP_SCRATCH (2 * SIZE_BUFFER_VALIDE_POS)

/* What Twinsen takes with him out of a scene, as on any change of scene: his
   magic ball and its trail, darts, the Protective spell and lightning. */
#define SCENE_KEEP_HERO_EXTRAS                                                                     \
    (EXTRA_MASK_WEAPON | EXTRA_TRAINEE | EXTRA_PROTECT | EXTRA_FOUDRE_STEP1 | EXTRA_FOUDRE_STEP2 | \
     EXTRA_FOUDRE_STEP3)

typedef struct {
    S32 Cube; /* -1: free */
    S32 Island;
    U32 Checksum;
    U32 Left; /* when it was left, counted in scenes kept */

    U8 *Buf; /* SaveContexteScene's bytes */
    S32 Size;

    /* What the scene keeps that the save keeps elsewhere */
    U8 VarCube[MAX_VARS_CUBE];
    U8 LittleKeys;
    U8 AnimateTexture;
    U8 BuggyPresent;

    /* What its objects started from, to know whether it still holds: the game
       variables its scripts can read, and their values */
    U8 Reads[MAX_VARS_GAME / 8];
    S16 VarGame[MAX_VARS_GAME];
    U8 NumBuggy;
    S32 BuggyPlace[MAX_BUGGYS][5];
} T_KEPT_SCENE;

static T_KEPT_SCENE Kept[SCENE_KEEP_MAX];
static T_KEPT_SCENE Entering; /* the one ChangeCube is entering, out of Kept */
static S32 EnteringKept = FALSE;
static S32 Resuming = FALSE;
static U32 KeptCount = 0;
static U8 Scratch[SCENE_KEEP_SCRATCH];

static const T_SETTING SceneKeepSettings[] = {
    {"SceneKeep", NULL, "scene_keep", &SceneKeep, SETTING_OR_DEFAULT, 0, 0, SCENE_KEEP_MAX, NULL, NULL, NULL, NULL,
     "Scenes kept as they were left, resumed on the way back in through a change-of-scene zone: 0 off, every "
     "scene starts afresh (the original); 1 the scene just left; up to 4",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
};
#define SCENE_KEEP_SETTING_COUNT ((S32)(sizeof(SceneKeepSettings) / sizeof(SceneKeepSettings[0])))

static void Forget(T_KEPT_SCENE *k) {
    free(k->Buf);
    k->Buf = NULL;
    k->Cube = -1;
}

static void ForgetAll(void) {
    S32 i;

    for (i = 0; i < SCENE_KEEP_MAX; i++) {
        if (Kept[i].Buf != NULL)
            Forget(&Kept[i]);
    }
    if (EnteringKept)
        Forget(&Entering);
    EnteringKept = FALSE;
    Resuming = FALSE;
}

static void BuggyPlace(S32 place[MAX_BUGGYS][5]) {
    S32 i;

    for (i = 0; i < MAX_BUGGYS; i++) {
        place[i][0] = ListBuggy[i].X;
        place[i][1] = ListBuggy[i].Y;
        place[i][2] = ListBuggy[i].Z;
        place[i][3] = ListBuggy[i].Cube;
        place[i][4] = ListBuggy[i].Beta;
    }
}

static void MarkRead(U8 *reads, S32 var) {
    reads[var >> 3] |= (U8)(1 << (var & 7));
}

/* The game variables the scene's life scripts can read. A script names one as
   the byte after the function that reads it (GERELIFE.CPP: LF_VAR_GAME and
   LF_USE_INVENTORY), or reads one function's own (LF_CHAPTER, and the holomap's
   flag at LM_SET_HOLO_POS); so marking every such byte pair in the scripts'
   bytes finds them all, with some that are only operands besides, which can
   only make a scene start afresh more often. LoadScene reads each script after
   its S16 size (DISKFUNC.CPP). */
static void ScriptsRead(U8 *reads) {
    S32 n, i, size;
    U8 *life;

    memset(reads, 0, MAX_VARS_GAME / 8);
    for (n = 0; n < NbObjets; n++) {
        life = ListObjet[n].PtrLife;
        if (life == NULL)
            continue;
        size = ReadLE_S16(life - 2);
        for (i = 0; i < size; i++) {
            switch (life[i]) {
            case LF_VAR_GAME:
            case LF_USE_INVENTORY:
                if (i + 1 < size)
                    MarkRead(reads, life[i + 1]);
                break;
            case LF_CHAPTER:
                MarkRead(reads, FLAG_CHAPTER);
                break;
            case LM_SET_HOLO_POS:
                MarkRead(reads, FLAG_HOLOMAP);
                break;
            }
        }
    }
}

/* Whether the world a kept scene's objects started from is still the one they
   would start from now: the game variables its scripts read, and the buggy's
   place. -1 if so; else the variable that changed, or MAX_VARS_GAME for the
   buggy. */
static S32 WhatMoved(const T_KEPT_SCENE *k) {
    S32 place[MAX_BUGGYS][5];
    S32 v;

    for (v = 0; v < MAX_VARS_GAME; v++) {
        if ((k->Reads[v >> 3] & (1 << (v & 7))) AND k->VarGame[v] != ListVarGame[v])
            return v;
    }
    BuggyPlace(place);
    if ((k->NumBuggy & ~BUGGY_PRESENT) != (NumBuggy & ~BUGGY_PRESENT) OR memcmp(k->BuggyPlace, place, sizeof(place)))
        return MAX_VARS_GAME;
    return -1;
}

static T_KEPT_SCENE *FreeSlot(void) {
    S32 i;
    S32 used = 0;
    T_KEPT_SCENE *oldest = NULL;

    for (i = 0; i < SCENE_KEEP_MAX; i++) {
        if (Kept[i].Buf != NULL AND i < SceneKeep) {
            used++;
            if (oldest == NULL OR Kept[i].Left < oldest->Left)
                oldest = &Kept[i];
        } else if (Kept[i].Buf != NULL) {
            Forget(&Kept[i]); /* scene_keep was lowered */
        }
    }
    if (used >= SceneKeep)
        Forget(oldest);
    for (i = 0; i < SceneKeep; i++) {
        if (Kept[i].Buf == NULL)
            return &Kept[i];
    }
    return NULL;
}

void SceneKeep_Leave(S32 oldcube) {
    T_KEPT_SCENE *k;
    T_EXTRA *ptre;
    U8 *memo;
    S32 size;
    S32 i;

    if (EnteringKept) /* an entry that never reached SceneKeep_Arrive */
        Forget(&Entering);
    EnteringKept = FALSE;
    Resuming = FALSE;

    if (SceneKeep <= 0 OR FlagLoadGame OR oldcube < 0) {
        ForgetAll();
        return;
    }

    /* The scene being entered is live from here on, so its kept copy goes
       whichever way it is entered. It resumes only through a zone, and only if
       the world it was left in still holds. */
    for (i = 0; i < SCENE_KEEP_MAX; i++) {
        if (Kept[i].Buf == NULL OR Kept[i].Cube != NumCube)
            continue;
        if (FlagChgCube == 1) {
            S32 moved = WhatMoved(&Kept[i]);

            if (moved < 0) {
                Entering = Kept[i];
                EnteringKept = TRUE;
                Kept[i].Buf = NULL;
                Kept[i].Cube = -1;
                break;
            }
            if (DbgCubeTrace AND moved == MAX_VARS_GAME)
                Log_Info("[cube] scene %d starts afresh: the buggy moved since it was left", (int)NumCube);
            else if (DbgCubeTrace)
                Log_Info("[cube] scene %d starts afresh: game variable %d, which its scripts read, changed since "
                         "it was left",
                         (int)NumCube, (int)moved);
        }
        Forget(&Kept[i]);
    }

    /* Only a scene left through a zone is kept: one left by a script may be in
       the middle of what the script was doing. */
    if (FlagChgCube != 1 OR oldcube == NumCube)
        return;

    /* What is Twinsen's leaves with him, as it does when the scene is cleared. */
    ForgetMecaPingouinCounter();
    ptre = ListExtra;
    for (i = 0; i < MAX_EXTRAS; i++, ptre++) {
        if (ptre->Sprite != -1 AND(ptre->Owner == NUM_PERSO OR(ptre->Flags & SCENE_KEEP_HERO_EXTRAS)))
            ptre->Sprite = -1;
    }

    memo = PtrSave;
    PtrSave = Scratch;
    SaveContexteScene();
    size = (S32)(PtrSave - Scratch);
    PtrSave = memo;

    if (size > SCENE_KEEP_SCRATCH) {
        Log_Error("scene_keep: scene %d needs %d bytes, more than %d; not kept", (int)oldcube, (int)size,
                  (int)SCENE_KEEP_SCRATCH);
        return;
    }

    k = FreeSlot();
    if (k == NULL)
        return;
    k->Buf = (U8 *)malloc((size_t)size);
    if (k->Buf == NULL)
        return;
    memcpy(k->Buf, Scratch, (size_t)size);
    k->Size = size;
    k->Cube = oldcube;
    k->Island = Island;
    k->Checksum = Checksum;
    k->Left = ++KeptCount;
    memcpy(k->VarCube, ListVarCube, sizeof(k->VarCube));
    k->LittleKeys = NbLittleKeys;
    k->AnimateTexture = AnimateTexture;
    k->BuggyPresent = (U8)(NumBuggy & BUGGY_PRESENT);
    ScriptsRead(k->Reads);
    memcpy(k->VarGame, ListVarGame, sizeof(k->VarGame));
    k->NumBuggy = NumBuggy;
    BuggyPlace(k->BuggyPlace);
}

S32 SceneKeep_Arrive(void) {
    Resuming = FALSE;
    if (!EnteringKept)
        return FALSE;

    /* Scene numbers are the game's, so another island's is another scene */
    if (Entering.Island != Island OR Entering.Checksum != Checksum) {
        Forget(&Entering);
        EnteringKept = FALSE;
        return FALSE;
    }
    Resuming = TRUE;
    return TRUE;
}

void SceneKeep_Resume(void) {
    T_OBJET hero;
    S32 protect;
    U8 *memo;
    S32 r;

    if (!Resuming OR !EnteringKept)
        return;
    Resuming = FALSE;

    /* LoadContexteScene reads the hero's record with the others', and the
       extras' read works out the Protective spell from what it finds: both are
       Twinsen's, who is not part of a kept scene. */
    memcpy(&hero, &ListObjet[NUM_PERSO], sizeof(hero));
    protect = ProtectActif;

    memo = PtrSave;
    PtrSave = Entering.Buf;
    SaveLoadSetReadLimit(Entering.Buf + Entering.Size);
    SaveLoadSetAbi(SAVELOAD_ABI_WIRE32); /* SaveContexteScene writes wire on every host */
    r = LoadContexteScene();
    SaveLoadSetAbi(SAVELOAD_ABI_AUTO);
    SaveLoadClearReadLimit();
    PtrSave = memo;

    memcpy(&ListObjet[NUM_PERSO], &hero, sizeof(hero));
    ProtectActif = protect;

    if (r == SAVELOAD_CTX_ERR) {
        Log_Error("scene_keep: scene %d could not be read back; it starts afresh", (int)NumCube);
        StartInitAllObjs();
    } else {
        memcpy(ListVarCube, Entering.VarCube, sizeof(Entering.VarCube));
        NbLittleKeys = Entering.LittleKeys;
        AnimateTexture = Entering.AnimateTexture;
        NumBuggy = (U8)((NumBuggy & ~BUGGY_PRESENT) | Entering.BuggyPresent);

        InitLoadedObjs();
        RestartMecaPingouin();
        if (FlagRain) /* as a load does (LoadContexte) */
            InitRain();

        if (DbgCubeTrace)
            Log_Info("[cube] scene %d resumed as it was left", (int)NumCube);
    }

    Forget(&Entering);
    EnteringKept = FALSE;
}

void SceneKeep_ReadConfig(void) {
    Settings_ReadConfig(SceneKeepSettings, SCENE_KEEP_SETTING_COUNT);
}

void SceneKeep_WriteConfig(void) {
    Settings_WriteConfig(SceneKeepSettings, SCENE_KEEP_SETTING_COUNT);
}

void SceneKeep_RegisterCvars(void) {
    Settings_RegisterCvars(SceneKeepSettings, SCENE_KEEP_SETTING_COUNT);
}

const T_SETTING *SceneKeep_Settings(S32 *count) {
    *count = SCENE_KEEP_SETTING_COUNT;
    return SceneKeepSettings;
}
