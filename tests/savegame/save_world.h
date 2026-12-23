#ifndef SAVE_WORLD_H
#define SAVE_WORLD_H

/* The save code's world. The engine declares much of it in C_EXTERN.H, which
 * brings every module with it, so what is only there is declared here. */

#include <SYSTEM/ADELINE_TYPES.H>
#include <SYSTEM/LIMITS.H>
#include <SYSTEM/TIMER.H>
#include <SVGA/CLIP.H>
#include <POLYGON/POLY.H>
#include <SVGA/SCREEN.H>
#include <SYSTEM/LZ.H>

#include "COMMON.H"
#include "INPUT.H"
#include "FLOW.H"
#include "HOLO.H"
#include "DART.H"
#include "BUGGY.H"
#include "PATCH.H"
#include "INVENT.H"
#include "RAIN.H"
#include "AMBIANCE.H"
#include "FOLLOWCAM.H"
#include "FOLLOWCAM_CFG.H"
#include "VALIDPOS.H"
#include "SAVEGAME.H"

#define SCENE_BYTES 4096

extern "C" U8 *BufSpeak;
extern U8 *PtrScene, *PtrPal, *PtrPalNormal;
extern S32 PtrSceneMem;
extern T_ZONE *ListZone, *PtrZoneClimb;
extern T_OBJET ListObjet[MAX_OBJETS];
extern T_EXTRA ListExtra[MAX_EXTRAS];
extern T_INCRUST_DISP ListIncrustDisp[MAX_INCRUST_DISP];
extern T_DART ListDart[MAX_DARTS];
extern T_INV_OBJ TabInv[MAX_INVENTORY];
extern S16 ListVarGame[MAX_VARS_GAME];
extern U8 ListVarCube[MAX_VARS_CUBE];
extern S8 ListArdoise[MAX_ARDOISE];
extern char PlayerName[MAX_SIZE_PLAYER_NAME + 1];
extern char GamePathname[ADELINE_MAX_PATH];

extern U8 ActionNormal, AnimateTexture, Bulle, CameraZone, CinemaMode, Comportement, CurrentArdoise, FlagClimbing;
extern U8 FlagRain, MagicBallCount, MagicBallType, MagicLevel, MagicPoint, NbArdoise, NbLittleKeys;
extern U8 NumObjFollow, NumVersion, PingouinActif, SaveBodyHero, SaveComportement, SaveComportementHero, Weapon;
extern S16 NbCloverBox;
extern U32 Checksum, ParmSampleDecalage, ParmSampleFrequence, ParmSampleVolume;
extern S32 CubeStartX, CubeStartY, CubeStartZ, DebCycleCinema, DemoSlide, DureeCycleCinema, ExtraConque, FlagChgCube;
extern S32 InvSelect, InventoryAction, LastJoyFlag, LastMyFire, LastMyJoy, LastYCinema, MagicBall, MagicBallFlags;
extern S32 NbGoldPieces, NbObjets, NbZlitosPieces, NbZones, NewCube, NumCube, RestartMusic, SceneStartX, SceneStartY;
extern S32 SceneStartZ, StartXCube, StartYCube, StartZCube, StartYFalling, TimerCinema, VueCamera;
extern S32 AlphaCam, BetaCam, GammaCam, AddBetaCam, VueDistance, VueOffsetX, VueOffsetY, VueOffsetZ, TimerAniPoly;

#endif
