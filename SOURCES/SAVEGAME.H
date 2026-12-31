#ifndef SAVEGAME_H
#define SAVEGAME_H

#include <stddef.h> /* NULL */

extern U8 *PtrSave;

#define MAX_SIZE_PLAYER_NAME 100 // Calculé avec des ',' par Isabelle

/* Layout of the object records LoadContexte reads. AUTO tries the legacy
 * 64-bit stride first and falls back to the 32-bit wire one; that guess is
 * unreliable when the context holds one or two objects, so a caller that knows
 * the layout passes it. SaveLoadLastAbi() reports what the last LoadContexte
 * read (WIRE32 or NATIVE). */
#define SAVELOAD_ABI_AUTO 0
#define SAVELOAD_ABI_WIRE32 1
#define SAVELOAD_ABI_NATIVE 2

#ifndef EDITLBA2
/* Issue #62: bounded reads — set before LoadContexte / load tail; clear after. */
void SaveLoadSetReadLimit(U8 *end_exclusive);
void SaveLoadClearReadLimit(void);

void SaveLoadSetAbi(S32 abi);
S32 SaveLoadLastAbi(void);
#endif

#ifdef DEMO
#define NB_DEMOSAVE 3
extern S32 CurrentDemoSave;
extern S32 NewDemoSave;
extern char *ListDemoSave[NB_DEMOSAVE];

/*--------------------------------------------------------------------------*/
extern S32 SetDemoSaveGame(S32 num);
/*--------------------------------------------------------------------------*/
#endif

/*--------------------------------------------------------------------------*/
extern void Save_SetAutoDisabled(S32 disabled);
extern S32 Save_AutoDisabled(void);
extern void AutoSaveGame(void);
/*--------------------------------------------------------------------------*/
extern void CurrentSaveGame(void);
/*--------------------------------------------------------------------------*/
/* TRUE when the whole save reached the file. FALSE leaves the file GamePathname
 * names as it was (SaveReplace). */
extern S32 SaveGame(S32 flagmess);
/* The 160x120 picture a save of this whole frame holds. */
extern void SavePictureOf(U8 *frame, U8 *out);
/*--------------------------------------------------------------------------*/
extern void LoadGameNumCube(void);
/*--------------------------------------------------------------------------*/
/* FALSE, and PlayerName left alone, when GamePathname names no save. */
extern S32 LoadGamePlayerName(void);
/*--------------------------------------------------------------------------*/
/* The name inside the save at path, into MAX_SIZE_PLAYER_NAME + 1 bytes, and the
 * scene number after it, which can be anything in a damaged file. FALSE for a file
 * that is no save (empty, or cut short in its first bytes). */
extern S32 ReadSaveName(const char *path, char *name, S32 *cube = NULL);
/*--------------------------------------------------------------------------*/
/* FALSE when the save GamePathname names is cut short or damaged. For before a
 * load: InitGame(-1) lets the game being played go. */
extern S32 LoadGameCheck(void);
/*--------------------------------------------------------------------------*/
extern U8 *LoadGameScreen(void);
/*--------------------------------------------------------------------------*/
/* LoadContexte() returns SAVELOAD_CTX_ERR on bounds/truncation failure (-1).
 * LoadGame() returns LOADGAME_ERR_CONTEXT (-2) for that and for any other file
 * it cannot read whole; ChangeCube then starts the scene afresh. */
#define SAVELOAD_CTX_ERR ((S32)(-1))
#define LOADGAME_ERR_CONTEXT ((S32)(-2))
extern S32 LoadGame(void);
/*--------------------------------------------------------------------------*/
extern S32 LoadGameOldVersion(void);
/*--------------------------------------------------------------------------*/
extern void SaveContexte(S32 savetimerrefhr);
/*--------------------------------------------------------------------------*/
extern S32 LoadContexte(S32 *savetimerrefhr);
/*--------------------------------------------------------------------------*/
/* The scene's part of the two above, on its own: scene_keep keeps a scene
   that was left with them (#538; ChangeCube, OBJECT.CPP). LoadContexteScene returns 0 or
   SAVELOAD_CTX_ERR. */
extern void SaveContexteScene(void);
extern S32 LoadContexteScene(void);
/*--------------------------------------------------------------------------*/

#ifndef EDITLBA2
/* Issue #62 host harness: --save-load-test <path> on lba2 sets these so
 * ChangeCube can emit SAVE_LOAD_TEST stage lines for the driver script. */
extern S32 SaveLoadTestMode;
#endif

#endif // SAVEGAME_H
