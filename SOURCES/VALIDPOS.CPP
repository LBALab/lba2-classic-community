#include "C_EXTERN.H"

#include "RETAILFIX.H"
#include "SAVEGAME.H"

S32 ValideCube;

S32 ValidePos = TRUE;
S32 LastValidePos = TRUE;

T_OBJET ValideHero;
U32 SizeOfBufferValidePos;
U8 *BufferValidePos;
S32 ValidePosAbi = SAVELOAD_ABI_WIRE32;

//▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
void SaveValidePos(void) {
    T_OBJET memoobj;
    S32 timerrefhr = TimerRefHR;
    T_OBJET *ptrobj = &ListObjet[NUM_PERSO];

    if (ptrobj->LifePoint <= 0)
        return;

    ValideCube = NumCube;

    memcpy(&memoobj, ptrobj, sizeof(T_OBJET));
    memcpy(ptrobj, &ValideHero, sizeof(T_OBJET));

    PtrSave = BufferValidePos;

    SaveContexte(timerrefhr);

    SizeOfBufferValidePos = (U32)(PtrSave - BufferValidePos);
    ValidePosAbi = SAVELOAD_ABI_WIRE32; /* SaveContexte writes wire on every host */

    memcpy(ptrobj, &memoobj, sizeof(T_OBJET));

#ifdef DEBUG_TOOLS
    if (SizeOfBufferValidePos >= SIZE_BUFFER_VALIDE_POS) {
        Message("Warning: BufferValidePos trop petit (ça a dû patché) !", TRUE);
    }
#endif
}

/* The objects go on from the point of their animation frame the snapshot has them
   at. InitLoadedGame runs on the clock of Twinsen's death, seconds later: without
   this each frame ends there, and the rest of its step is lost with the position
   InitLoadedObjs puts back. A walker has the ground to stand on; a flier's height is
   only the sum of its steps (#498). ObjectSetInterDep follows the clock back when
   RestartValidePos sets it to the snapshot's. */
static void KeepObjectFrames(void) {
    S32 n;

    for (n = 1; n < NbObjets; n++) {
        T_OBJET *ptrobj = &ListObjet[n];
        T_OBJ_3D *ptr3d = &ptrobj->Obj;

        if (!(ptrobj->Flags & SPRITE_3D) AND ptr3d->Body.Num != -1) {
            U32 late = TimerRefHR - ptr3d->Time;

            ptr3d->Time += late;
            ptr3d->LastTimer += late;
            ptr3d->NextTimer += late;
        }
    }
}

//▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
void RestartValidePos(void) {
    S32 flagload;
    S32 savetimerrefhr;

    PtrSave = BufferValidePos;

#ifndef EDITLBA2
    SaveLoadSetReadLimit(BufferValidePos + SIZE_BUFFER_VALIDE_POS);
    SaveLoadSetAbi(ValidePosAbi);
#endif
    flagload = LoadContexte(&savetimerrefhr);
#ifndef EDITLBA2
    SaveLoadSetAbi(SAVELOAD_ABI_AUTO);
    SaveLoadClearReadLimit();
#endif

    if (flagload == SAVELOAD_CTX_ERR)
        return;

    if (!flagload) {
        if (RetailFix_On(RETAIL_FIX_FLIGHT_HEIGHT))
            KeepObjectFrames();
        InitLoadedGame();
    } else {
        LoadFile3dObjects();
    }

    NewCube = -1;

    ChoicePalette();
    CameraCenter(0);
    RestoreTimer();
    SetTimerHR(savetimerrefhr);
    SaveTimer();
}
