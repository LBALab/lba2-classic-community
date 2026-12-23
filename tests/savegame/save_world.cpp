/* The globals and calls SOURCES/SAVEGAME.CPP needs, for test_whole_save. The
 * calls do nothing, but for the save folder and the picture. */

#include "C_EXTERN.H"
#include "INPUT.H"
#include "IMAGE_LOAD.H"
#include "SAVEGAME.H"
#include "FOLLOWCAM.H"

#include <SVGA/SCREEN.H>
#include <GPU/GPURENDERER.H>

#include <stdio.h>

#include "save_world.h"

static T_ZONE Zones[MAX_ZONES];
static T_PATCH Patches[MAX_PATCHES];
static U8 Scene[SCENE_BYTES], Speak[640 * 480 + RECOVER_AREA], Framebuffer[640 * 480 + RECOVER_AREA];
static U8 Staging[640 * 480], ValidBuffer[SIZE_BUFFER_VALIDE_POS], Palette[768];

U8 *PtrScene = Scene;
S32 PtrSceneMem = SCENE_BYTES;
T_ZONE *ListZone = Zones;
T_PATCH *ListPatches = Patches;
U8 *BufferValidePos = ValidBuffer;
U8 *PtrPal = Palette, *PtrPalNormal = Palette;
U8 *ImageStaging = Staging;
extern "C" {
U8 *BufSpeak = Speak;
void *Screen = Framebuffer;
void *Log = Framebuffer;
U32 ModeDesiredX = 640, ModeDesiredY = 480;
S32 ClipWindowXMin, ClipWindowYMin, ClipWindowXMax = 639, ClipWindowYMax = 479;
volatile U32 TimerRefHR;
volatile S32 CmptMemoTimerRef;
}

T_OBJET ListObjet[MAX_OBJETS];
T_EXTRA ListExtra[MAX_EXTRAS];
T_INCRUST_DISP ListIncrustDisp[MAX_INCRUST_DISP];
S_PART_FLOW ListPartFlow[MAX_FLOWS];
T_DART ListDart[MAX_DARTS];
T_ARROW TabArrow[MAX_OBJECTIF + MAX_CUBE];
T_INV_OBJ TabInv[MAX_INVENTORY];
S_BUGGY ListBuggy[MAX_BUGGYS];
S16 ListVarGame[MAX_VARS_GAME];
U8 ListVarCube[MAX_VARS_CUBE];
S8 ListArdoise[MAX_ARDOISE];
char PlayerName[MAX_SIZE_PLAYER_NAME + 1];
char GamePathname[ADELINE_MAX_PATH];

U8 ActionNormal, AnimateTexture, Bulle, CameraZone, CinemaMode, Comportement, CurrentArdoise, FlagClimbing;
U8 FlagRain, MagicBallCount, MagicBallType, MagicLevel, MagicPoint, NbArdoise, NbLittleKeys, NumBuggy;
U8 NumObjFollow, NumVersion, PingouinActif, SaveBodyHero, SaveComportement, SaveComportementHero, Weapon;
S16 NbCloverBox;
U32 Checksum, LastInput, ParmSampleDecalage, ParmSampleFrequence, ParmSampleVolume, SizeOfBufferValidePos;
S32 AddBetaCam, AlphaCam, BetaCam, GammaCam, CubeStartX, CubeStartY, CubeStartZ, DebCycleCinema, DemoSlide;
S32 DureeCycleCinema, ExtraConque, FlagChgCube, InvSelect, InventoryAction, LastJoyFlag, LastMyFire, LastMyJoy;
S32 LastTimer, TimerAniPoly, LastValidePos, LastYCinema, MagicBall, MagicBallFlags, NbGoldPieces, NbObjets, NbPatches;
S32 NbZlitosPieces, NbZones, NewCube, NumCube, ProtectActif, RestartMusic, RestartRainSample;
S32 SceneStartX, SceneStartY, SceneStartZ, StartXCube, StartYCube, StartZCube, StartYFalling, TimerCinema;
S32 ValideCube, ValidePos, ValidePosAbi, VueCamera, VueDistance, VueOffsetX, VueOffsetY, VueOffsetZ;
T_ZONE *PtrZoneClimb;

/* ---- calls ---- */

extern "C" {
void SetClipWindow(S32, S32, S32, S32) {}
void MemoClipWindow() {}
void RestoreClipWindow() {}
void ScaleBox(S32, S32, S32, S32, void *, S32, S32, S32, S32, void *) {}
void SaveTimer() {}
void RestoreTimer() {}
void SetTimerHR(U32) {}
void GetSavePath(char *out, U16 size, const char *name) { snprintf(out, size, "%s", name ? name : ""); }
S32 GpuRenderer_IsActive(void) { return FALSE; }
S32 GpuRenderer_ReadbackPresented(void *, U32, U32) { return FALSE; }

/* The picture SaveGame puts in the file: plain, so it packs. */
void SaveBlock(void *, void *buffer, S32, S32, S32, S32) {
    U8 *p = (U8 *)buffer;
    for (S32 n = 0; n < 160 * 120; n++)
        p[n] = (U8)(n / 160);
}
}

U8 SearchBoundColRGB(U8, U8, U8, U8 *, U8, U8) { return 0; }
void IncrustGrm(T_ZONE *) {}
void CameraCenter(S32) {}
void ChoicePalette(void) {}
void HQ_StopSample() {}
void FollowCamForgetLoan(void) {}
void FollowCamNoteOwnPitch(S32) {}
void InitRain(void) {}
